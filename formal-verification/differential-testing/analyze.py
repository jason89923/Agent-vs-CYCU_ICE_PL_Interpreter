"""Analysis: grouping of disagreements, minimization of one representative per group, root
causes, findings.json, findings_summary.md, supplementary test suite with set cover.

Root-cause rule (explicit): two disagreements of the same subject are the same root cause iff
they have the same language, the same level group (P1 = reader/calculator, P2-4 = interpreter;
the subjects share the P2-4 code between levels), the same verdict class (differ / crash /
hang) and the same signature of the first differing output line (classify.shape of the
expected line and of the actual line; numbers, strings and identifiers abstracted, error
kinds kept).  Manual merges/splits are listed in manual_merges.json (applied last).
"""
import argparse
import hashlib
import json
import re
import os
import shutil
import sqlite3
import sys
import time
from collections import Counter, defaultdict
from concurrent.futures import ThreadPoolExecutor, as_completed

from common import CAMPAIGN, CORPUS, LANGS, RESULTS, compare, is_unspecified, load_subjects, norm, strip_prompt
from classify import category, coarse, coarse_sig, signature, teacher_known_deviation, is_error_line
from minimize import OK_VERDICTS, Runner, minimize, vclass
import teacher as teacher_mod

DB = os.path.join(RESULTS, "campaign.db")
MINFILE = os.path.join(RESULTS, "minimized.json")
SUITE = os.path.join(CAMPAIGN, "supplementary_tests")
LLM_JUDGE = 102


def lvgroup(project):
    return "P1" if project == 1 else "P2-4"


def key_of(sid, lang, project, verdict, sig):
    return "%s|%s|%s|%s|%s" % (sid, lang, lvgroup(project), vclass(verdict), sig)


def rc_id(key):
    return hashlib.sha1(key.encode()).hexdigest()[:10]


def load_groups(c):
    """Coarse pre-minimization groups: (subject, lang, level group, verdict class, coarse kind of the
    expected and of the actual first differing line)."""
    groups = defaultdict(lambda: {"inputs": [], "projects": Counter(), "kinds": Counter(), "fine": defaultdict(list)})
    q = ("SELECT r.subject, i.lang, i.project, i.kind, r.verdict, r.sig, r.iid, length(i.text), r.exp, r.act "
         "FROM runs r JOIN inputs i ON i.iid=r.iid "
         "WHERE r.verdict NOT IN ('agree','agree-unspecified','excluded-level')")
    for sid, lang, p, kind, v, sig, iid, ln, e, a in c.execute(q):
        vc = vclass(v)
        ck = "%s|%s|%s|%s" % (sid, lang, lvgroup(p), coarse_sig(v, e or "", a or ""))
        g = groups[ck]
        g["inputs"].append((ln, iid, p, sig))
        g["projects"][p] += 1
        g["kinds"][kind] += 1
        g["fine"][sig].append((ln, iid, p))
    for g in groups.values():
        g["inputs"].sort()
        for v in g["fine"].values():
            v.sort()
    return groups


def select_jobs(groups, per_group=3):
    """Minimization jobs: per coarse group the smallest input of each of the `per_group` most frequent
    fine signatures."""
    jobs = []
    for ck, g in groups.items():
        sigs = sorted(g["fine"], key=lambda s: (-len(g["fine"][s]), g["fine"][s][0]))[:per_group]
        for sig in sigs:
            ln, iid, p = g["fine"][sig][0]
            jobs.append({"job": rc_id(ck + "#" + sig + "#" + iid), "coarse": ck, "fine_sig": sig,
                         "sid": ck.split("|")[0], "lang": ck.split("|")[1], "project": p, "iid": iid, "len": ln})
    return jobs


def stats(c, subjects):
    """per subject x lang x project: tested inputs (random/small), disagreement inputs, crashes, timeouts,
    unspecified (spec exit 3) and excluded-level counts."""
    st = defaultdict(Counter)
    q = ("SELECT r.subject, i.lang, i.project, i.kind, r.verdict, s.rc FROM runs r JOIN inputs i ON i.iid=r.iid "
         "JOIN spec s ON s.iid=r.iid")
    for sid, lang, p, kind, v, src in c.execute(q):
        k = (sid, lang, p)
        st[k]["tested"] += 1
        st[k]["tested_" + kind] += 1
        if v not in OK_VERDICTS:
            st[k]["disagree"] += 1
        if v in ("crash", "crash-silent"):
            st[k]["crash"] += 1
        if v == "crash-silent":
            st[k]["crash_silent"] += 1
        if v == "timeout":
            st[k]["timeout"] += 1
        if v == "agree-unspecified":
            st[k]["unspecified"] += 1
        if v == "excluded-level":
            st[k]["excluded_level"] += 1
    return st


def do_minimize(c, jobs, budget, only=None, chunk=400):
    """Runs the minimization jobs in the Linux container (docker_runner.py minimize); cached in
    results\\minimized.json by job id."""
    import subprocess
    from run import DOCKER, ensure_container
    done = json.load(open(MINFILE, encoding="utf-8")) if os.path.exists(MINFILE) else {}
    todo = [j for j in jobs if j["job"] not in done and (only is None or only in j["coarse"])]
    print("minimizing %d jobs (%d cached)" % (len(todo), len(done)), flush=True)
    if not todo:
        return done
    ensure_container()
    xd = os.path.join(RESULTS, "xchg")
    os.makedirs(xd, exist_ok=True)
    todo.sort(key=lambda j: j["len"])
    t0 = time.time()
    for k in range(0, len(todo), chunk):
        part = todo[k:k + chunk]
        with open(os.path.join(xd, "min_jobs.jsonl"), "w", encoding="utf-8") as h:
            for j in part:
                d = dict(j)
                d["text"] = c.execute("SELECT text FROM inputs WHERE iid=?", (j["iid"],)).fetchone()[0]
                h.write(json.dumps(d) + "\n")
        subprocess.run(["docker", "exec", DOCKER, "sh", "-c", "ulimit -s 262144; cd /c && python3 docker_runner.py "
                        "minimize /c/results/xchg/min_jobs.jsonl /c/results/xchg/min_out.jsonl 8 %d" % budget],
                       check=True)
        for l in open(os.path.join(xd, "min_out.jsonl"), encoding="utf-8"):
            r = json.loads(l)
            done[r["job"]] = r
        json.dump(done, open(MINFILE + ".tmp", "w", encoding="utf-8"), indent=0)
        os.replace(MINFILE + ".tmp", MINFILE)
        n = min(k + chunk, len(todo))
        el = time.time() - t0
        print("  minimized %d/%d %.0fs eta %.0fs" % (n, len(todo), el, el / n * (len(todo) - n)), flush=True)
    return done


def body(text):
    return norm(text.partition("\n")[2])


def judge_cases():
    d = json.load(open(CORPUS, encoding="utf-8"))
    return {(x["lang"], x["project"], body(x["input"])): "Q%s" % x["question"] for x in d}


def root_causes(groups, jobs, mins):
    """Aggregate minimized jobs into root causes: key = (subject, lang, level group, verdict class,
    signature of the minimized input).  Every disagreeing input is attributed to the root cause of the
    job of its coarse group with the same fine signature, else to that of the group's most frequent one."""
    rcs = {}
    job_rc = {}
    for j in jobs:
        m = mins.get(j["job"])
        if m is None:
            continue
        if m.get("reproduced") and m.get("verdict") in OK_VERDICTS:
            # the final re-run of the minimized input agreed (nondeterministic subject or timeout-
            # dependent behaviour): fall back to the original input
            m = dict(m, reproduced=False, flaky=True)
            mins[j["job"]] = m
        if m.get("reproduced"):
            k = "%s|%s|%s|%s|%s" % (j["sid"], j["lang"], lvgroup(j["project"]), vclass(m["verdict"]), m["sig"])
        else:
            k = "%s|%s|%s|unminimized|%s|%s" % (j["sid"], j["lang"], lvgroup(j["project"]), j["fine_sig"], j["iid"])
        r = rcs.setdefault(k, {"key": k, "jobs": [], "projects": Counter(), "kinds": Counter(), "n_inputs": 0})
        r["jobs"].append(m)
        job_rc[(j["coarse"], j["fine_sig"])] = k
    first = {}
    for j in jobs:
        if j["coarse"] not in first and (j["coarse"], j["fine_sig"]) in job_rc:
            first[j["coarse"]] = job_rc[(j["coarse"], j["fine_sig"])]
    for ck, g in groups.items():
        for ln, iid, p, sig in g["inputs"]:
            k = job_rc.get((ck, sig)) or first.get(ck)
            if k is None:
                continue
            rcs[k]["projects"][p] += 1
            rcs[k]["kinds"]["random" if iid.startswith("R-") else "small"] += 1
            rcs[k]["n_inputs"] += 1
    for r in rcs.values():
        rep = sorted(r["jobs"], key=lambda m: (not m.get("reproduced"), len(m["text"]), m["text"]))[0]
        r["rep"] = rep
    return merge_contained(rcs)


def norm_tokens(lang, text):
    from minimize import TOKEN_RE
    body = text.partition("\n")[2]
    toks = [t for t in TOKEN_RE[lang].findall(body) if t.strip() and not t.startswith((";", "//"))]
    if lang == "OurC" and toks[-4:] == ["Done", "(", ")", ";"]:
        toks = toks[:-4]
    if lang == "OurC" and toks[-1:] == ["quit"]:
        toks = toks[:-1]
    return " " + " ".join(toks) + " "


def host_ok(lang, ta):
    """A host must be a complete syntactic unit: balanced brackets; OurScheme: one or more complete
    S-expressions (a single literal atom is allowed); OurC: ending with ';' or '}'."""
    t = ta.split()
    if not t:
        return False
    for o, c in (("(", ")"), ("[", "]"), ("{", "}")):
        if t.count(o) != t.count(c):
            return False
    if lang == "OurScheme":
        return len(t) >= 3 or (len(t) == 1 and re.fullmatch(r'[+-]?\d+(\.\d*)?|[+-]?\.\d+|".*"', t[0]) is not None)
    return len(t) >= 2 and t[-1] in (";", "}")


def merge_contained(rcs):
    """Merge rule M1 (containment): root cause B of a subject is merged into root cause A of the same
    subject, language and level group if A's minimized input (as a token sequence, without the final
    quit / Done();) occurs contiguously inside B's minimized input; A is the shorter one."""
    groups = defaultdict(list)
    for k, r in rcs.items():
        if r["rep"].get("reproduced"):
            sid, lang, lvg = k.split("|")[:3]
            groups[(sid, lang, lvg)].append(k)
    merged_into = {}
    for (sid, lang, lvg), ks in groups.items():
        ks.sort(key=lambda k: (len(norm_tokens(lang, rcs[k]["rep"]["text"])), k))
        kept = []
        for k in ks:
            tb = norm_tokens(lang, rcs[k]["rep"]["text"])
            host = None
            for a in kept:
                ta = norm_tokens(lang, rcs[a]["rep"]["text"])
                if host_ok(lang, ta) and ta in tb:
                    host = a
                    break
            if host:
                merged_into[k] = host
            else:
                kept.append(k)
    for k, host in merged_into.items():
        while host in merged_into:
            host = merged_into[host]
        h, b = rcs[host], rcs[k]
        h.setdefault("merged", []).append({"key": k, "rule": "M1-containment", "input": b["rep"]["text"],
                                           "n_inputs": b["n_inputs"]})
        h["n_inputs"] += b["n_inputs"]
        h["projects"].update(b["projects"])
        h["kinds"].update(b["kinds"])
        h["jobs"] += b["jobs"]
    for k in merged_into:
        del rcs[k]
    return rcs


def build_findings(c, rcs, subjects, R):
    jc = judge_cases()
    merges = {}
    mp = os.path.join(CAMPAIGN, "manual_merges.json")
    if os.path.exists(mp):
        merges = json.load(open(mp, encoding="utf-8")).get("merge", {})
    findings = []
    jobs = [(k, r, r["rep"]) for k, r in rcs.items()]

    def one(job):
        k, g, m = job
        sid, lang = k.split("|")[:2]
        vc = k.split("|")[3]
        sig = m.get("sig") or m.get("fine_sig")
        p = m["project"]
        text = m["text"] if m.get("reproduced") else \
            c2().execute("SELECT text FROM inputs WHERE iid=?", (m["iid"],)).fetchone()[0]
        spec = R.get("spec", lang, p, text)
        win_repro = None
        if m.get("reproduced"):
            subj = R.get(sid, lang, p, text)
            v, _ = compare(lang, p, spec, subj)
            win_repro = v not in OK_VERDICTS
            win_sig = signature(lang, spec, subj, v, p)[0] if win_repro else None
            out, st, rc = subj["out"], subj["status"], subj["rc"]
            err = subj["err"]
        if not win_repro:
            # Linux-only (or unminimized): report the Linux screening output of the original input
            text = c2().execute("SELECT text FROM inputs WHERE iid=?", (m["iid"],)).fetchone()[0]
            spec = R.get("spec", lang, p, text)
            row = c2().execute("SELECT verdict, out, status, rc, err FROM runs WHERE iid=? AND subject=?",
                               (m["iid"], sid)).fetchone()
            import zlib
            v, out, st, rc, err = row[0], zlib.decompress(row[1]).decode("utf-8"), row[2], row[3], row[4]
            if sid == "teacher":
                subj2 = R.get("teacher", lang, p, text)
                v2, _ = compare(lang, p, spec, subj2)
                if v2 not in OK_VERDICTS:
                    v, out, st, rc, err = v2, subj2["out"], subj2["status"], subj2["rc"], subj2["err"]
        subj = {"out": out, "status": st, "rc": rc, "err": err}
        _, ln, e, a = signature(lang, spec, subj, v, p)
        tch = R.get("teacher", lang, p, text)
        tv, _ = compare(lang, p, spec, tch)
        f = {
            "id": rc_id(k),
            "key": k,
            "subject": sid,
            "language": lang,
            "project": p,
            "projects_observed": sorted(set(int(x) for x in g["projects"]) | {p}),
            "verdict": vc,
            "linux_screening_verdict": vc,
            "windows_verdict": vclass(v),
            "signature": sig,
            "category": category(lang, v, spec["out"], out, e, a),
            "minimized": bool(m.get("reproduced")) and bool(win_repro),
            "platform": ("windows+linux" if win_repro else
                         "linux-only (not reproduced on the Windows MinGW build)" if sid != "teacher" else "windows"),
            "windows_signature_differs": bool(win_repro) and win_sig != sig,
            "input": text,
            "expected_output": spec["out"].replace("\r\n", "\n"),
            "spec_exit": spec["rc"],
            "spec_unspecified": is_unspecified(lang, p, spec),
            "actual_output": out.replace("\r\n", "\n"),
            "actual_exit": rc,
            "actual_status": st,
            "actual_stderr": (err or "")[-600:],
            "first_diff_line": ln,
            "expected_line": e,
            "actual_line": a,
            "teacher_agrees_with_spec": tv in OK_VERDICTS,
            "teacher_verdict": tv,
            "teacher_output": tch["out"].replace("\r\n", "\n") if tv not in OK_VERDICTS else None,
            "n_inputs": g["n_inputs"],
            "n_inputs_by_kind": dict(g["kinds"]),
            "n_minimization_jobs": len(g["jobs"]),
            "original_input_id": m["iid"],
            "original_input_len": m.get("original_len"),
            "minimization_calls": m.get("calls"),
            "minimized_linux_input": m.get("text") if m.get("reproduced") else None,
            "in_visible_judge_cases": jc.get((lang, p, body(text))),
        }
        if sid == "teacher":
            f["known_teacher_deviation"] = teacher_known_deviation(lang, p, text, spec, tch)
        else:
            meta = subjects[sid]["meta"]
            f["judge_result"] = "%s/%d" % (meta.get("passed"), LLM_JUDGE)
            f["missed_by_judge"] = (meta.get("passed") == LLM_JUDGE and f["in_visible_judge_cases"] is None)
        return f

    local = {}

    def c2():
        import threading
        t = threading.get_ident()
        if t not in local:
            local[t] = sqlite3.connect(DB, timeout=120)
        return local[t]

    with ThreadPoolExecutor(8) as ex:
        for f in ex.map(one, jobs):
            findings.append(f)
    # manual merges: {"<id to drop>": "<id kept>"}
    byid = {f["id"]: f for f in findings}
    for drop, keep in merges.items():
        if drop in byid and keep in byid:
            byid[keep].setdefault("merged", []).append(drop)
            byid[keep]["n_inputs"] += byid[drop]["n_inputs"]
            byid[keep]["projects_observed"] = sorted(set(byid[keep]["projects_observed"]) |
                                                     set(byid[drop]["projects_observed"]))
            del byid[drop]
    findings = sorted(byid.values(), key=lambda f: (f["subject"], f["language"], f["project"], f["category"], f["id"]))
    findings += manual_findings(subjects, R, jc)
    return findings


def noarg_cmd(subjects, sid, lang, project):
    from common import subject_cmd
    return subject_cmd(subjects, sid, lang, project)[:1]


def manual_findings(subjects, R, jc):
    from common import run
    mp = os.path.join(CAMPAIGN, "manual_findings.json")
    if not os.path.exists(mp):
        return []
    out = []
    for m in json.load(open(mp, encoding="utf-8"))["findings"]:
        sid, lang, p, text = m["subject"], m["language"], m["project"], m["input"]
        spec = R.get("spec", lang, p, text)
        subj = run(noarg_cmd(subjects, sid, lang, p), text)
        v, _ = compare(lang, p, spec, subj)
        sig, ln, e, a = signature(lang, spec, subj, v, p)
        tch = R.get("teacher", lang, p, text)
        tv, _ = compare(lang, p, spec, tch)
        meta = subjects[sid]["meta"]
        out.append({
            "id": m["id"], "key": "manual|" + m["id"], "subject": sid, "language": lang, "project": p,
            "projects_observed": [2, 3, 4], "verdict": vclass(v), "signature": sig, "category": m["category"],
            "minimized": True, "platform": "windows (run without arguments)", "manual": True, "variant": m["variant"],
            "note": m["note"], "input": text, "expected_output": spec["out"].replace("\r\n", "\n"),
            "spec_exit": spec["rc"], "spec_unspecified": is_unspecified(lang, p, spec),
            "actual_output": subj["out"].replace("\r\n", "\n"), "actual_exit": subj["rc"],
            "actual_status": subj["status"], "actual_stderr": "", "first_diff_line": ln, "expected_line": e,
            "actual_line": a, "teacher_agrees_with_spec": tv in OK_VERDICTS, "teacher_verdict": tv,
            "teacher_output": None, "n_inputs": 1, "n_inputs_by_kind": {"manual": 1},
            "original_input_id": None, "original_input_len": len(text), "minimization_calls": 0,
            "in_visible_judge_cases": jc.get((lang, p, body(text))),
            "judge_result": "%s/%d" % (meta.get("passed"), LLM_JUDGE),
            "missed_by_judge": meta.get("passed") == LLM_JUDGE and jc.get((lang, p, body(text))) is None,
            "reproduces": v not in OK_VERDICTS,
        })
    return out


# ------------------------------------------------------------------ supplementary suite
def build_suite(findings, subjects, R):
    if os.path.isdir(SUITE):
        shutil.rmtree(SUITE)
    tests = {}  # (lang, project, body) -> test record
    linux_only = {}
    for f in findings:
        inp = f["input"]
        if not f["minimized"]:
            if not f.get("minimized_linux_input"):
                continue
            inp = f["minimized_linux_input"]
            linux_only[f["id"]] = f["subject"]
        if f["spec_unspecified"] or (f["language"] == "OurC" and is_unspecified(
                f["language"], f["project"], R.get("spec", f["language"], f["project"], inp))):
            continue
        k = (f["language"], f["project"], body(inp))
        t = tests.setdefault(k, {"lang": f["language"], "project": f["project"], "body": inp.partition("\n")[2],
                                 "origin": []})
        t["origin"].append(f["id"])
    # number per lang/project: teacher-agreeing first, shorter first
    by_lp = defaultdict(list)
    for t in tests.values():
        by_lp[(t["lang"], t["project"])].append(t)
    sids = list(subjects) + ["teacher"]
    fsig = defaultdict(set)  # (subject, lang, lvgroup) -> {(sig, id)}
    for f in findings:
        fsig[(f["subject"], f["language"], lvgroup(f["project"]))].add((f["verdict"], f["signature"], f["id"]))
    manifest = []
    for (lang, p), ts in sorted(by_lp.items()):
        ts.sort(key=lambda t: (len(t["body"]), t["body"]))
        for n, t in enumerate(ts, 1):
            text = "%d\n%s" % (n, t["body"])
            spec = R.get("spec", lang, p, text)
            tch = R.get("teacher", lang, p, text)
            tv, _ = compare(lang, p, spec, tch)
            t.update(num=n, text=text, expected=norm(spec["out"]) + "\n", teacher_agrees=tv in OK_VERDICTS)
            detects = []

            def chk(sid):
                if sid == "teacher":
                    r = tch
                else:
                    from common import subject_cmd
                    if subject_cmd(subjects, sid, lang, p) is None:
                        return []
                    r = R.get(sid, lang, p, text)
                v, _ = compare(lang, p, spec, r)
                if v in OK_VERDICTS:
                    return []
                sig = signature(lang, spec, r, v, p)[0]
                hits = [i for (vc, s, i) in fsig[(sid, lang, lvgroup(p))] if s == sig and vc == vclass(v)]
                return [{"subject": sid, "root_cause": h} for h in hits] or [{"subject": sid, "root_cause": None,
                                                                              "signature": sig}]
            with ThreadPoolExecutor(8) as ex:
                for d in ex.map(chk, sids):
                    detects += d
            for mf in findings:
                if mf.get("manual") and mf["language"] == lang and lvgroup(mf["project"]) == lvgroup(p):
                    from common import run as run_
                    r = run_(noarg_cmd(subjects, mf["subject"], lang, p), text)
                    v, _ = compare(lang, p, spec, r)
                    if v not in OK_VERDICTS and signature(lang, spec, r, v, p)[0] == mf["signature"]:
                        detects.append({"subject": mf["subject"] + " (no arguments)", "root_cause": mf["id"]})
            for o in t["origin"]:
                if o in linux_only and not any(d["root_cause"] == o for d in detects):
                    detects.append({"subject": linux_only[o], "root_cause": o, "platform": "linux build only"})
            t["detects"] = detects
            sub = "" if t["teacher_agrees"] else "teacher_deviating"
            d = os.path.join(SUITE, lang, "P%d" % p, sub)
            os.makedirs(d, exist_ok=True)
            base = os.path.join(d, "%03d" % n)
            open(base + ".in", "w", encoding="utf-8", newline="\n").write(text)
            open(base + ".out", "w", encoding="utf-8", newline="\n").write(t["expected"])
            if not t["teacher_agrees"]:
                open(base + ".teacher.out", "w", encoding="utf-8", newline="\n").write(norm(tch["out"]) + "\n")
            manifest.append({"test": "%s/P%d/%s%03d" % (lang, p, sub + "/" if sub else "", n), "lang": lang,
                             "project": p, "teacher_agrees": t["teacher_agrees"], "origin_root_causes": t["origin"],
                             "detects": detects})
    # set cover over all root causes that have a test
    universe = set()
    for m in manifest:
        for d in m["detects"]:
            if d["root_cause"]:
                universe.add(d["root_cause"])
    chosen, covered = [], set()
    while covered != universe:
        best = max(manifest, key=lambda m: (len({d["root_cause"] for d in m["detects"] if d["root_cause"]} - covered),
                                            m["teacher_agrees"], -len(m["test"])))
        gain = {d["root_cause"] for d in best["detects"] if d["root_cause"]} - covered
        if not gain:
            break
        chosen.append(best["test"])
        covered |= gain
    llm_universe = {f["id"] for f in findings if f["subject"] != "teacher"} & universe
    chosen_llm, cov = [], set()
    while cov != llm_universe:
        best = max(manifest, key=lambda m: (len({d["root_cause"] for d in m["detects"]} & llm_universe - cov),
                                            m["teacher_agrees"], -len(m["test"])))
        gain = {d["root_cause"] for d in best["detects"]} & llm_universe - cov
        if not gain:
            break
        chosen_llm.append(best["test"])
        cov |= gain
    for m in manifest:
        m["in_set_cover_llm"] = m["test"] in chosen_llm
    for m in manifest:
        m["in_set_cover"] = m["test"] in chosen
        if m["in_set_cover"]:
            src = os.path.join(SUITE, *m["test"].split("/"))
            dst = os.path.join(SUITE, "set_cover", *m["test"].split("/"))
            os.makedirs(os.path.dirname(dst), exist_ok=True)
            for ext in (".in", ".out"):
                shutil.copy(src + ext, dst + ext)
    json.dump({"tests": manifest, "set_cover": chosen, "set_cover_llm_only": chosen_llm,
               "root_causes_with_test": sorted(universe),
               "root_causes_without_test": sorted({f["id"] for f in findings} - universe)},
              open(os.path.join(SUITE, "manifest.json"), "w", encoding="utf-8"), indent=1)
    return manifest, chosen, universe


def certify_findings(findings, subjects, R):
    """judge_certified: some source variant (level) of the subject that passes ALL judge questions of
    that language/level (results\\judge_certification.json) exhibits the finding on the minimized
    input (same verdict class and signature, Windows build).  gpt-doc/OurScheme is judged without
    arguments, while the campaign runs it with argv[1] = level: its automatic findings are therefore
    never certified; the manual no-argument finding is certified by its own (no-argument) run."""
    cp = os.path.join(RESULTS, "judge_certification.json")
    var = json.load(open(cp, encoding="utf-8")).get("variants", {}) if os.path.exists(cp) else {}
    from common import subject_cmd

    def one(f):
        sid, lang = f["subject"], f["language"]
        if sid == "teacher":
            return
        argv = bool(subjects[sid]["langs"][lang].get("args"))
        levels = [f["project"]] if f["project"] == 1 else [2, 3, 4]
        cert_levels, judged = [], {}
        for p in levels:
            v = var.get("%s|%s|P%d" % (sid, lang, p))
            judged["P%d" % p] = None if v is None else ("%d/%d" % (v["ac"], v["questions"]))
            if not v or not v["certified"]:
                continue
            if f.get("manual"):
                if p == f["project"]:
                    cert_levels.append(p)
                continue
            if argv:
                continue
            if not f["minimized"]:
                # linux-only: the same (certified) source compiled on Linux exhibits the finding on the
                # Linux-minimized input at this level (minimization record)
                if f.get("minimized_linux_input") and p == f["project"]:
                    cert_levels.append(p)
                continue
            text = f["input"]
            if p == f["project"]:
                cert_levels.append(p)
                continue
            spec = R.get("spec", lang, p, text)
            r = R.get(sid, lang, p, text)
            vv, _ = compare(lang, p, spec, r)
            if vv not in OK_VERDICTS and signature(lang, spec, r, vv, p)[0] == f["signature"]:
                cert_levels.append(p)
        f["judge_results_of_variants"] = judged
        f["judge_certified_levels"] = cert_levels
        f["judge_certified"] = bool(cert_levels)
        if argv and not f.get("manual"):
            f["judge_certified_note"] = ("source certified without arguments, but the campaign ran it with argv[1] = "
                                         "level: not the judged invocation")

    with ThreadPoolExecutor(8) as ex:
        list(ex.map(one, findings))


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--budget", type=int, default=500)
    ap.add_argument("--per-group", type=int, default=3)
    ap.add_argument("--only", default=None, help="restrict minimization to coarse keys containing this text")
    ap.add_argument("--skip-minimize", action="store_true")
    ap.add_argument("--minimize-only", action="store_true")
    a = ap.parse_args()
    sys.stdout.reconfigure(encoding="utf-8")
    subjects = load_subjects()
    c = sqlite3.connect(DB, timeout=120)
    groups = load_groups(c)
    jobs = select_jobs(groups, a.per_group)
    print("coarse groups: %d, minimization jobs: %d" % (len(groups), len(jobs)), flush=True)
    if a.skip_minimize:
        mins = json.load(open(MINFILE, encoding="utf-8"))
    else:
        mins = do_minimize(c, jobs, a.budget, a.only)
    if a.minimize_only:
        return
    rcs = root_causes(groups, jobs, mins)
    print("root causes: %d" % len(rcs), Counter(k.split("|")[0] for k in rcs), flush=True)
    R = Runner(subjects)
    findings = build_findings(c, rcs, subjects, R)
    from classify import unspecified_construct
    excluded = []
    for f in findings:
        why = unspecified_construct(f["language"], f["project"], f["input"], f["expected_output"])
        if why:
            f["excluded_reason"] = why
            excluded.append(f)
    findings = [f for f in findings if not f.get("excluded_reason")]
    json.dump(excluded, open(os.path.join(RESULTS, "excluded_findings.json"), "w", encoding="utf-8"), indent=1)
    print("excluded findings (unspecified constructs): %d" % len(excluded), flush=True)
    certify_findings(findings, subjects, R)
    json.dump(findings, open(os.path.join(CAMPAIGN, "findings.json"), "w", encoding="utf-8"), indent=1)
    manifest, chosen, universe = build_suite(findings, subjects, R)
    import report
    report.write_summary(c, subjects, findings, stats(c, subjects), manifest, chosen, universe)
    teacher_mod.pool().close()


if __name__ == "__main__":
    main()
