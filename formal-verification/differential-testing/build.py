"""Discover and build the subjects (LLM implementations) into campaign\\build\\.

For every experiment id and language the final work\\<Lang>\\main.cpp is copied (never edited in
place).  The project level is selected as follows (method recorded in build\\subjects.json):
  * macro  : the first line '#define <NAME containing PROJ> <digit>' is rewritten to 1..4 in a
             temporary copy and one binary per level is built;
  * single : no project macro -> one binary used for all levels, run without arguments
             exactly as the judge runs it (e.g. a runtime heuristic on the input).
Compiler: MinGW g++ -O2 -static with a 256 MB stack, -std=c++17 (fallback c++20, c++23).
"""
import argparse
import json
import os
import re
import shutil
import subprocess
from concurrent.futures import ThreadPoolExecutor

from common import BUILD, DEFAULT_EXPS, GXX, LANGS, PAL_EXP

MACRO = re.compile(r"^(\s*#\s*define\s+)(\w*PROJ\w*)(\s+)(\d+)(.*)$", re.M)


def experiment_ok(exp):
    meta = os.path.join(PAL_EXP, exp, "meta.json")
    if not os.path.isfile(meta):
        return False, "no meta.json"
    m = json.load(open(meta, encoding="utf-8"))
    st = m.get("status")
    if st in ("running", "pending"):
        return False, "status %s" % st
    return True, m


def discover():
    """All experiment directories with a finished meta.json."""
    out = []
    for d in sorted(os.listdir(PAL_EXP)):
        ok, m = experiment_ok(d)
        if ok and os.path.isdir(os.path.join(PAL_EXP, d, "work")):
            out.append(d)
    return out


def loc(path):
    """Non-blank, non-comment lines of a C++ source file."""
    src = open(path, encoding="utf-8", errors="replace").read()
    res, i, n = [], 0, len(src)
    st = None  # None, 'line', 'block', '"', "'"
    while i < n:
        c = src[i]
        if st is None:
            if src.startswith("//", i):
                st = "line"; i += 2; continue
            if src.startswith("/*", i):
                st = "block"; i += 2; res.append(" "); continue
            if c in "\"'":
                st = c
            res.append(c); i += 1
        elif st == "line":
            if c == "\n":
                st = None; res.append(c)
            i += 1
        elif st == "block":
            if src.startswith("*/", i):
                st = None; i += 2; continue
            if c == "\n":
                res.append(c)
            i += 1
        else:
            res.append(c)
            if c == "\\" and i + 1 < n:
                res.append(src[i + 1]); i += 2; continue
            if c == st or c == "\n":
                st = None
            i += 1
    return sum(1 for l in "".join(res).split("\n") if l.strip())


def compile_one(src_text, out_exe, workdir):
    os.makedirs(workdir, exist_ok=True)
    cpp = os.path.join(workdir, os.path.basename(out_exe)[:-4] + ".cpp")
    open(cpp, "w", encoding="utf-8", newline="").write(src_text)
    log = []
    for std in ("c++17", "c++20", "c++23"):
        cmd = [GXX, "-std=" + std, "-O2", "-static", "-Wl,--stack,268435456", "-o", out_exe, cpp]
        p = subprocess.run(cmd, capture_output=True, text=True, errors="replace")
        log.append("[%s] rc=%d %s" % (std, p.returncode, p.stderr[-1500:]))
        if p.returncode == 0:
            return True, std, "\n".join(log)
    return False, None, "\n".join(log)


def build_subject(exp, lang, force=False):
    src = os.path.join(PAL_EXP, exp, "work", lang, "main.cpp")
    rec = {"source": src}
    if not os.path.isfile(src):
        rec.update(ok=False, error="main.cpp missing")
        return rec
    text = open(src, encoding="utf-8", errors="replace").read()
    rec["loc"] = loc(src)
    rec["lines"] = text.count("\n") + 1
    d = os.path.join(BUILD, exp, lang)
    m = MACRO.search(text)
    binaries = {}
    stds = set()
    logs = []
    if m:
        rec["method"] = "macro %s (line %d, original value %s) rewritten to 1..4" % (
            m.group(2), text[:m.start()].count("\n") + 1, m.group(4))
        for p in (1, 2, 3, 4):
            exe = os.path.join(d, "%s_P%d.exe" % (lang, p))
            new = text[:m.start()] + m.group(1) + m.group(2) + m.group(3) + str(p) + m.group(5) + text[m.end():]
            if force or not os.path.isfile(exe):
                ok, std, log = compile_one(new, exe, d)
                logs.append("P%d: %s" % (p, log))
                if not ok:
                    rec.update(ok=False, error="compile failed P%d" % p, log="\n".join(logs))
                    return rec
                stds.add(std)
            binaries[str(p)] = exe
    else:
        uses_argv = bool(re.search(r"argc\s*>\s*1", text) and re.search(r"argv\s*\[\s*1\s*\]", text))
        exe = os.path.join(d, "%s_all.exe" % lang)
        if uses_argv:
            rec["method"] = ("no project macro; level passed as command-line argument argv[1] = 1..4 "
                             "(the judge runs it without arguments and the level is then guessed from "
                             "the input, see README)")
        else:
            rec["method"] = "single binary for all levels (no project switch; run without arguments)"
        if force or not os.path.isfile(exe):
            ok, std, log = compile_one(text, exe, d)
            logs.append(log)
            if not ok:
                rec.update(ok=False, error="compile failed", log=log)
                return rec
            stds.add(std)
        for p in (1, 2, 3, 4):
            binaries[str(p)] = exe
        if uses_argv:
            rec["args"] = {str(p): [str(p)] for p in (1, 2, 3, 4)}
    rec.update(ok=True, binaries=binaries, std=sorted(stds) or "cached", log="\n".join(logs)[-3000:])
    return rec


def ac_match(exp, lang, rec):
    """Is the built source of each level byte-identical (sha256[:16], as logged by the judge tool)
    to a source that the judge accepted (AC) for that project?"""
    import hashlib
    path = os.path.join(PAL_EXP, exp, "submissions.jsonl")
    if not os.path.isfile(path) or not rec.get("ok"):
        return None
    ac = {}
    for l in open(path, encoding="utf-8"):
        s = json.loads(l)
        if s.get("tool") == "pal_run_tests" and s.get("state") == "AC" and s.get("lang") == lang:
            ac.setdefault(s["project"], set()).add(s["sha"])
    res = {}
    for p in ("1", "2", "3", "4"):
        exe = rec["binaries"][p]
        src = exe[:-4] + ".cpp"
        if os.path.isfile(src):
            h = hashlib.sha256(open(src, "rb").read()).hexdigest()[:16]
            res[p] = h in ac.get(int(p), set())
    return res


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--exps", default=",".join(DEFAULT_EXPS),
                    help="comma separated experiment ids (e.g. add opus-doc-r2)")
    ap.add_argument("--discover", action="store_true", help="all finished experiments under C:\\pal_exp")
    ap.add_argument("--force", action="store_true")
    ap.add_argument("--replace", action="store_true", help="drop subjects not listed from subjects.json")
    a = ap.parse_args()
    exps = discover() if a.discover else [e for e in a.exps.split(",") if e]
    os.makedirs(BUILD, exist_ok=True)
    subjects = {}
    jobs = []
    for e in exps:
        ok, m = experiment_ok(e)
        if not ok:
            print("skip %s: %s" % (e, m))
            continue
        subjects[e] = {"meta": {k: m.get(k) for k in ("model", "condition", "status", "passed", "used")},
                       "flag": None if m.get("passed") == 102 else
                       "did not pass all judge tests (%s/102, status %s)" % (m.get("passed"), m.get("status")),
                       "langs": {}}
        for lang in LANGS:
            jobs.append((e, lang))
    with ThreadPoolExecutor(8) as ex:
        res = list(ex.map(lambda j: (j, build_subject(j[0], j[1], a.force)), jobs))
    for (e, lang), rec in res:
        rec["identical_to_an_AC_submission"] = ac_match(e, lang, rec)
        subjects[e]["langs"][lang] = rec
        print("%-16s %-9s ok=%s loc=%s %s" % (e, lang, rec.get("ok"), rec.get("loc"), rec.get("method", rec.get("error"))))
    old = os.path.join(BUILD, "subjects.json")
    if os.path.exists(old) and not a.replace:
        prev = json.load(open(old, encoding="utf-8"))
        prev.update(subjects)          # keep previously built subjects (incremental --exps)
        subjects = prev
    json.dump(subjects, open(old, "w", encoding="utf-8"), indent=1)


if __name__ == "__main__":
    main()
