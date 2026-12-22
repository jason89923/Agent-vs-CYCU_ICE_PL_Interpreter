"""Execution of all subjects and the spec on the generated inputs (methods A and B).

Database: results\\campaign.db
  inputs(iid, lang, project, kind, descr, text)
  spec(iid, rc, out, err)                       (out zlib-compressed)
  runs(iid, subject, verdict, status, rc, sig, line, exp, act, out, err)
       out (compressed) is kept only for non-agreeing runs.
Resumable: inputs that already have a result for a subject are skipped.
"""
import argparse
import os
import sqlite3
import sys
import threading
import time
import zlib
from concurrent.futures import ThreadPoolExecutor, as_completed

from common import LANGS, PROJECTS, RESULTS, SPEC_EXE, compare, load_subjects, run, subject_cmd
from classify import signature
import gen
import teacher

DB = os.path.join(RESULTS, "campaign.db")
_local = threading.local()


def z(s):
    return zlib.compress(s.encode("utf-8", errors="replace"), 6)


def unz(b):
    return zlib.decompress(b).decode("utf-8") if b is not None else None


def connect():
    os.makedirs(RESULTS, exist_ok=True)
    c = sqlite3.connect(DB, timeout=120)
    c.execute("PRAGMA journal_mode=WAL")
    c.executescript("""
    CREATE TABLE IF NOT EXISTS inputs(iid TEXT PRIMARY KEY, lang TEXT, project INT, kind TEXT, descr TEXT, text TEXT);
    CREATE TABLE IF NOT EXISTS spec(iid TEXT PRIMARY KEY, rc INT, out BLOB, err TEXT);
    CREATE TABLE IF NOT EXISTS runs(iid TEXT, subject TEXT, verdict TEXT, status TEXT, rc INT, sig TEXT,
        line INT, exp TEXT, act TEXT, out BLOB, err TEXT, PRIMARY KEY(iid, subject));
    CREATE INDEX IF NOT EXISTS runs_v ON runs(subject, verdict);
    """)
    return c


def populate(c, n_random, small):
    have = {r[0] for r in c.execute("SELECT kind || lang || project FROM inputs GROUP BY kind, lang, project")}
    rows = []
    for lang in LANGS:
        for p in PROJECTS:
            cnt = c.execute("SELECT COUNT(*) FROM inputs WHERE kind='random' AND lang=? AND project=?",
                            (lang, p)).fetchone()[0]
            if cnt < n_random:
                for i, (iid, d, t) in enumerate(gen.random_inputs(lang, p, n_random)):
                    if i >= cnt:
                        rows.append((iid, lang, p, "random", d, t))
            if small and ("small" + lang + str(p)) not in have:
                for iid, d, t in gen.small_scope(lang, p):
                    rows.append((iid, lang, p, "small", d, t))
    c.executemany("INSERT OR IGNORE INTO inputs VALUES (?,?,?,?,?,?)", rows)
    c.commit()
    print("inserted %d inputs" % len(rows), flush=True)


def spec_run(lang, project, text):
    return run([SPEC_EXE[lang], str(project)], text, timeout=120)


def work(item, subjects, sids):
    """Spec + Windows-side subjects (the teacher via the harness pool; others as processes)."""
    iid, lang, p, text, spec_row, todo = item
    if spec_row is None:
        spec = spec_run(lang, p, text)
        new_spec = spec
    else:
        spec = spec_row
        new_spec = None
    res = []
    for sid in todo:
        if sid == "teacher":
            r = teacher.pool().run(lang, p, text)
        else:
            cmd = subject_cmd(subjects, sid, lang, p)
            if cmd is None:
                continue
            r = run(cmd, text)
        v, _ = compare(lang, p, spec, r)
        if v in ("agree", "agree-unspecified", "excluded-level"):
            res.append((iid, sid, v, r["status"], r["rc"], None, None, None, None, None, None))
        else:
            sig, ln, e, a = signature(lang, spec, r, v, p)
            res.append((iid, sid, v, r["status"], r["rc"], sig, ln, e[:500], a[:500], z(r["out"]),
                        (r["err"] or "")[-1500:]))
    return iid, new_spec, res


def execute(c, subjects, sids, kinds, langs, projects, jobs, limit=None):
    q = ("SELECT i.iid, i.lang, i.project, i.text, s.rc, s.out, s.err FROM inputs i LEFT JOIN spec s ON s.iid=i.iid "
         "WHERE i.kind IN (%s) AND i.lang IN (%s) AND i.project IN (%s) ORDER BY i.iid" % (
             ",".join("'%s'" % k for k in kinds), ",".join("'%s'" % l for l in langs),
             ",".join(str(p) for p in projects)))
    done = {}
    for iid, sid in c.execute("SELECT iid, subject FROM runs"):
        done.setdefault(iid, set()).add(sid)
    items = []
    for iid, lang, p, text, rc, out, err in c.execute(q).fetchall():
        todo = [s for s in sids if s not in done.get(iid, ())]
        if not todo and rc is not None:
            continue
        spec_row = None if rc is None else {"rc": rc, "out": unz(out), "err": err, "status": "ok"}
        items.append((iid, lang, p, text, spec_row, todo))
        if limit and len(items) >= limit:
            break
    print("to run: %d inputs" % len(items), flush=True)
    t0 = time.time()
    n = 0
    with ThreadPoolExecutor(jobs) as ex:
        futs = [ex.submit(work, it, subjects, sids) for it in items]
        for f in as_completed(futs):
            iid, new_spec, res = f.result()
            if new_spec is not None:
                c.execute("INSERT OR REPLACE INTO spec VALUES (?,?,?,?)",
                          (iid, new_spec["rc"], z(new_spec["out"]), (new_spec["err"] or "")[-2000:]))
            c.executemany("INSERT OR REPLACE INTO runs VALUES (?,?,?,?,?,?,?,?,?,?,?)", res)
            n += 1
            if n % 200 == 0:
                c.commit()
                el = time.time() - t0
                print("  %d/%d  %.0fs  eta %.0fs" % (n, len(items), el, el / n * (len(items) - n)), flush=True)
    c.commit()


DOCKER = "pal-campaign-runner"


def ensure_container():
    import subprocess
    st = subprocess.run(["docker", "inspect", "-f", "{{.State.Running}}", DOCKER], capture_output=True, text=True)
    if st.stdout.strip() != "true":
        subprocess.run(["docker", "rm", "-f", DOCKER], capture_output=True)
        subprocess.run(["docker", "run", "-d", "--name", DOCKER, "-v", "%s:/c" % os.path.dirname(RESULTS),
                        "verify-tools", "sleep", "infinity"], check=True, capture_output=True)
    # unmodified spec sources (without build outputs) for the Linux rebuild
    import shutil
    for lang in ("OurScheme", "OurC"):
        src = os.path.dirname(os.path.dirname(os.path.dirname(os.path.dirname(SPEC_EXE[lang]))))
        dst = os.path.join(os.path.dirname(RESULTS), "build", "spec_src", lang)
        if not os.path.isdir(dst):
            shutil.copytree(src, dst, ignore=shutil.ignore_patterns(".lake", "disagreements", "tests", "probes"))
    hs = os.path.join(os.path.dirname(RESULTS), "build", "reference")
    if not os.path.isdir(hs):
        from common import REFERENCE_DIR
        shutil.copytree(REFERENCE_DIR, hs, ignore=shutil.ignore_patterns("*.txt", "*.md"))
    subprocess.run(["docker", "exec", DOCKER, "sh", "/c/docker_setup.sh"], check=True, capture_output=True)


def docker_phase(c, subjects, kinds, langs, projects, chunk=4000, jobs=8):
    """C++ subjects in the Linux container (fast process creation)."""
    import base64
    import json
    import subprocess
    ensure_container()
    sids = list(subjects)
    done = {}
    for iid, sid in c.execute("SELECT iid, subject FROM runs WHERE subject != 'teacher'"):
        done.setdefault(iid, set()).add(sid)
    q = ("SELECT i.iid, i.lang, i.project, i.text, s.rc, s.out, s.err FROM inputs i JOIN spec s ON s.iid=i.iid "
         "WHERE i.kind IN (%s) AND i.lang IN (%s) AND i.project IN (%s) ORDER BY i.iid" % (
             ",".join("'%s'" % k for k in kinds), ",".join("'%s'" % l for l in langs),
             ",".join(str(p) for p in projects)))
    rows = []
    for iid, lang, p, text, rc, out, err in c.execute(q):
        skip = sorted(done.get(iid, set()))
        if len(skip) >= len(sids):
            continue
        rows.append({"iid": iid, "lang": lang, "project": p, "text": text, "skip": skip,
                     "spec": {"rc": rc, "out": unz(out), "err": err, "status": "ok"}})
    print("docker phase: %d inputs" % len(rows), flush=True)
    xd = os.path.join(RESULTS, "xchg")
    os.makedirs(xd, exist_ok=True)
    t0 = time.time()
    for k in range(0, len(rows), chunk):
        part = rows[k:k + chunk]
        fin, fout = os.path.join(xd, "batch.jsonl"), os.path.join(xd, "out.jsonl")
        with open(fin, "w", encoding="utf-8") as h:
            for r in part:
                h.write(json.dumps(r) + "\n")
        if os.path.exists(fout):
            os.remove(fout)
        subprocess.run(["docker", "exec", DOCKER, "sh", "-c",
                        "ulimit -s 262144; cd /c && python3 docker_runner.py run /c/results/xchg/batch.jsonl "
                        "/c/results/xchg/out.jsonl %d" % jobs], check=True)
        res = []
        for l in open(fout, encoding="utf-8"):
            r = json.loads(l)
            if r[9] is not None:
                r[9] = base64.b64decode(r[9])
            res.append(tuple(r))
        c.executemany("INSERT OR REPLACE INTO runs VALUES (?,?,?,?,?,?,?,?,?,?,?)", res)
        c.commit()
        el = time.time() - t0
        n = min(k + chunk, len(rows))
        print("  docker %d/%d  %.0fs  eta %.0fs" % (n, len(rows), el, el / n * (len(rows) - n)), flush=True)


def reclassify(c):
    """Re-apply compare()/signature() to all stored non-agreeing runs (after a rule change)."""
    rows = c.execute("SELECT r.iid, r.subject, r.status, r.rc, r.out, r.err, i.lang, i.project, s.rc, s.out, s.err "
                     "FROM runs r JOIN inputs i ON i.iid=r.iid JOIN spec s ON s.iid=r.iid "
                     "WHERE r.verdict NOT IN ('agree','agree-unspecified','excluded-level')").fetchall()
    changed = 0
    for iid, sid, st, rc, out, err, lang, p, src, sout, serr in rows:
        spec = {"rc": src, "out": unz(sout), "err": serr, "status": "ok"}
        r = {"out": unz(out), "status": st, "rc": rc, "err": err}
        v, _ = compare(lang, p, spec, r)
        if v in ("agree", "agree-unspecified", "excluded-level"):
            c.execute("UPDATE runs SET verdict=?, sig=NULL, line=NULL, exp=NULL, act=NULL, out=NULL "
                      "WHERE iid=? AND subject=?", (v, iid, sid))
        else:
            sig, ln, e, a = signature(lang, spec, r, v, p)
            c.execute("UPDATE runs SET verdict=?, sig=?, line=?, exp=?, act=? WHERE iid=? AND subject=?",
                      (v, sig, ln, e[:500], a[:500], iid, sid))
        changed += 1
    c.commit()
    print("reclassified %d runs" % changed, flush=True)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--n-random", type=int, default=2500, help="random inputs per language and project")
    ap.add_argument("--no-small", action="store_true")
    ap.add_argument("--kinds", default="random,small")
    ap.add_argument("--langs", default=",".join(LANGS))
    ap.add_argument("--projects", default="1,2,3,4")
    ap.add_argument("--subjects", default="teacher",
                    help="subjects run on Windows in the 'win' phase (default: teacher only)")
    ap.add_argument("--phase", default="win,docker", help="win (spec + teacher) and/or docker (C++ subjects)")
    ap.add_argument("--jobs", type=int, default=8)
    ap.add_argument("--limit", type=int, default=None)
    ap.add_argument("--populate-only", action="store_true")
    a = ap.parse_args()
    subjects = load_subjects()
    sids = [s for s in a.subjects.split(",") if s]
    c = connect()
    populate(c, a.n_random, not a.no_small)
    if a.populate_only:
        return
    kinds, langs, projects = a.kinds.split(","), a.langs.split(","), [int(x) for x in a.projects.split(",")]
    if "win" in a.phase:
        execute(c, subjects, sids, kinds, langs, projects, a.jobs, a.limit)
    if "docker" in a.phase:
        docker_phase(c, subjects, kinds, langs, projects)
    if "reclassify" in a.phase:
        reclassify(c)


if __name__ == "__main__":
    sys.stdout.reconfigure(encoding="utf-8")
    main()
