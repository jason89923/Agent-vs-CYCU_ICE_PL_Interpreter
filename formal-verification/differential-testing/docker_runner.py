"""Runs INSIDE the docker container (image verify-tools, Linux, g++ 13): bulk execution of the
C++ subjects (method A/B screening).  The Windows MinGW builds are used to re-verify every
finding (minimize.py), so the reported findings do not depend on this Linux build.

  python3 docker_runner.py build                      compile build/**/<Lang>_P<n>.cpp -> /work/...linux
  python3 docker_runner.py run <batch.jsonl> <out.jsonl> [jobs]
"""
import glob
import json
import os
import subprocess
import sys
import zlib
import base64
from concurrent.futures import ThreadPoolExecutor

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from common import compare, load_subjects, run, subject_cmd  # noqa: E402
from classify import signature  # noqa: E402

HERE = os.path.dirname(os.path.abspath(__file__))


def build():
    srcs = sorted(glob.glob(os.path.join(HERE, "build", "*", "*", "*.cpp")))

    def one(src):
        rel = os.path.relpath(src, os.path.join(HERE, "build"))
        exe = os.path.join("/work", rel[:-4] + ".linux")
        os.makedirs(os.path.dirname(exe), exist_ok=True)
        if os.path.exists(exe) and os.path.getmtime(exe) > os.path.getmtime(src):
            return rel, "cached"
        for std in ("c++17", "c++20", "c++23"):
            p = subprocess.run(["g++", "-std=" + std, "-O2", "-o", exe, src], capture_output=True, text=True)
            if p.returncode == 0:
                return rel, std
        return rel, "FAILED " + p.stderr[-500:]

    with ThreadPoolExecutor(8) as ex:
        for rel, st in ex.map(one, srcs):
            print(rel, st, flush=True)


def runbatch(fin, fout, jobs=8):
    subjects = load_subjects()
    sids = list(subjects)
    rows = [json.loads(l) for l in open(fin, encoding="utf-8")]

    def one(row):
        lang, p, text, spec = row["lang"], row["project"], row["text"], row["spec"]
        res = []
        for sid in sids:
            if sid in row.get("skip", []):
                continue
            cmd = subject_cmd(subjects, sid, lang, p, platform="linux")
            if cmd is None:
                continue
            r = run(cmd, text)
            v, _ = compare(lang, p, spec, r)
            if v in ("agree", "agree-unspecified", "excluded-level"):
                res.append([row["iid"], sid, v, r["status"], r["rc"], None, None, None, None, None, None])
            else:
                sig, ln, e, a = signature(lang, spec, r, v, p)
                res.append([row["iid"], sid, v, r["status"], r["rc"], sig, ln, e[:500], a[:500],
                            base64.b64encode(zlib.compress(r["out"].encode("utf-8", "replace"))).decode(),
                            (r["err"] or "")[-1500:]])
        return res

    n = 0
    with open(fout + ".part", "w", encoding="utf-8") as h, ThreadPoolExecutor(jobs) as ex:
        for res in ex.map(one, rows):
            for r in res:
                h.write(json.dumps(r) + "\n")
            n += 1
            if n % 2000 == 0:
                print("  %d/%d" % (n, len(rows)), flush=True)
    os.replace(fout + ".part", fout)


def specval(fin, fout, jobs=8):
    """Linux spec (and every 10th input: Linux teacher harness) vs the stored Windows results."""
    from common import SPEC_EXE, norm
    import teacher
    rows = [json.loads(l) for l in open(fin, encoding="utf-8")]

    def one(row):
        lang, p, text = row["lang"], row["project"], row["text"]
        r = run([SPEC_EXE[lang], str(p)], text, timeout=120)
        res = {"iid": row["iid"], "spec_same": norm(r["out"]) == norm(row["spec"]["out"]) and r["rc"] == row["spec"]["rc"]}
        if row.get("teacher_verdict"):
            t = teacher.pool(jobs).run(lang, p, text)
            v, _ = compare(lang, p, row["spec"], t)
            res["teacher_same"] = v == row["teacher_verdict"]
            res["teacher_verdict_linux"] = v
        return res

    with open(fout + ".part", "w", encoding="utf-8") as h, ThreadPoolExecutor(jobs) as ex:
        for res in ex.map(one, rows):
            h.write(json.dumps(res) + "\n")
    os.replace(fout + ".part", fout)
    teacher.pool().close()


def minimize_jobs(fin, fout, jobs=8, budget=300):
    from minimize import Runner, minimize
    import teacher
    import time
    subjects = load_subjects()
    R = Runner(subjects)
    rows = [json.loads(l) for l in open(fin, encoding="utf-8")]

    def one(j):
        t0 = time.time()
        try:
            m = minimize(R, j["sid"], j["lang"], j["project"], j["text"], budget=budget)
        except Exception as e:  # noqa: BLE001
            m = {"reproduced": False, "text": j["text"], "error": repr(e)}
        m.update(job=j["job"], coarse=j["coarse"], fine_sig=j["fine_sig"], sid=j["sid"], lang=j["lang"],
                 project=j["project"], iid=j["iid"], original_len=j["len"], seconds=round(time.time() - t0, 1))
        return m

    with open(fout + ".part", "w", encoding="utf-8") as h, ThreadPoolExecutor(jobs) as ex:
        for m in ex.map(one, rows):
            h.write(json.dumps(m) + "\n")
            h.flush()
    os.replace(fout + ".part", fout)
    teacher.pool().close()


if __name__ == "__main__":
    if sys.argv[1] == "build":
        build()
    elif sys.argv[1] == "minimize":
        minimize_jobs(sys.argv[2], sys.argv[3], int(sys.argv[4]), int(sys.argv[5]))
    elif sys.argv[1] == "specval":
        specval(sys.argv[2], sys.argv[3], int(sys.argv[4]) if len(sys.argv) > 4 else 8)
    else:
        runbatch(sys.argv[2], sys.argv[3], int(sys.argv[4]) if len(sys.argv) > 4 else 8)
