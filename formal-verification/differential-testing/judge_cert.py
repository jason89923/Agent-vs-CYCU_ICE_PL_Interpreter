"""Certify every built source variant against the full PAL judge.

For each subject, language and level n the source variant exactly as built
(build\\<exp>\\<Lang>\\<Lang>_P<n>.cpp, or the unchanged <Lang>_all.cpp for gpt-doc/OurScheme, which the
judge runs without arguments) is submitted for every question of that language/level.
Results (cached, resumable): results\\judge_certification.json
The API key is read from the VS Code mcp.json and never printed or stored.
"""
import hashlib
import json
import os
import sys
import threading
import time
import urllib.request
from concurrent.futures import ThreadPoolExecutor

from common import RESULTS, load_subjects

MCP = r"C:\OneDrive\OneDrive - Advantest\Desktop\C++\.vscode\mcp.json"
URL = "http://localhost:3001/execute_code"
QUESTIONS = {"OurC": {1: 12, 2: 14, 3: 16, 4: 12}, "OurScheme": {1: 10, 2: 16, 3: 12, 4: 10}}
OUT = os.path.join(RESULTS, "judge_certification.json")
_lock = threading.Lock()


def api_key():
    import re
    txt = open(MCP, encoding="utf-8").read()
    txt = re.sub(r"^\s*//.*$", "", txt, flags=re.M)  # tolerate comments
    return json.loads(txt)["servers"]["pal"]["env"]["PAL_API_KEY"]


def submit(key, code, lang, project, q, retries=3):
    body = json.dumps({"code": code, "language": "cpp", "project_language": lang, "project": project,
                       "question": q}).encode("utf-8")
    for a in range(retries):
        try:
            req = urllib.request.Request(URL, data=body, method="POST", headers={
                "Content-Type": "application/json", "Authorization": "Bearer " + key})
            with urllib.request.urlopen(req, timeout=300) as r:
                d = json.loads(r.read().decode("utf-8", errors="replace"))
            return d.get("state") or d.get("status") or "?", {k: v for k, v in d.items()
                                                               if k in ("state", "status", "test_no", "message")}
        except Exception as e:  # noqa: BLE001
            err = repr(e)[:200]
            time.sleep(5 * (a + 1))
    return "ERROR", {"error": err}


def variant_source(subjects, sid, lang, p):
    rec = subjects[sid]["langs"][lang]
    exe = rec["binaries"][str(p)]
    return exe[:-4] + ".cpp"


def main():
    subjects = load_subjects()
    key = api_key()
    res = json.load(open(OUT, encoding="utf-8")) if os.path.exists(OUT) else {"runs": {}}
    jobs = []
    for sid in subjects:
        for lang in ("OurC", "OurScheme"):
            if not subjects[sid]["langs"][lang].get("ok"):
                continue
            for p in (1, 2, 3, 4):
                src = variant_source(subjects, sid, lang, p)
                code = open(src, encoding="utf-8", errors="replace").read()
                h = hashlib.sha256(code.encode("utf-8")).hexdigest()[:16]
                for q in range(1, QUESTIONS[lang][p] + 1):
                    k = "%s|%s|%d|%d|%s" % (sid, lang, p, q, h)
                    if k in res["runs"] and res["runs"][k]["state"] not in ("ERROR", "?"):
                        continue
                    jobs.append((k, code, lang, p, q))
    print("judge submissions to do: %d" % len(jobs), flush=True)

    def one(j):
        k, code, lang, p, q = j
        st, info = submit(key, code, lang, p, q)
        time.sleep(0.3)
        return k, st, info

    n = 0
    with ThreadPoolExecutor(4) as ex:
        for k, st, info in ex.map(one, jobs):
            with _lock:
                res["runs"][k] = {"state": st, **info}
                n += 1
                if n % 20 == 0 or n == len(jobs):
                    summarize(res, subjects)
                    json.dump(res, open(OUT + ".tmp", "w", encoding="utf-8"), indent=0)
                    os.replace(OUT + ".tmp", OUT)
                    print("  %d/%d" % (n, len(jobs)), flush=True)
    summarize(res, subjects)
    json.dump(res, open(OUT, "w", encoding="utf-8"), indent=0)
    for k, v in sorted(res["variants"].items()):
        print("%-40s %s %d/%d %s" % (k, "CERTIFIED" if v["certified"] else "-", v["ac"], v["questions"],
                                     " ".join(v["failed"][:8])))


def summarize(res, subjects):
    """variants[sid|lang|P<n>] = {sha, ac, questions, failed, certified} for the current sources."""
    var = {}
    for sid in subjects:
        for lang in ("OurC", "OurScheme"):
            if not subjects[sid]["langs"][lang].get("ok"):
                continue
            for p in (1, 2, 3, 4):
                code = open(variant_source(subjects, sid, lang, p), encoding="utf-8", errors="replace").read()
                h = hashlib.sha256(code.encode("utf-8")).hexdigest()[:16]
                nq = QUESTIONS[lang][p]
                sts = [res["runs"].get("%s|%s|%d|%d|%s" % (sid, lang, p, q, h), {}).get("state") for q in range(1, nq + 1)]
                var["%s|%s|P%d" % (sid, lang, p)] = {
                    "sha256_16": h, "questions": nq, "ac": sum(1 for s in sts if s == "AC"),
                    "complete": all(s not in (None, "ERROR", "?") for s in sts),
                    "failed": ["Q%d:%s" % (q, s) for q, s in enumerate(sts, 1) if s != "AC"],
                    "certified": all(s == "AC" for s in sts)}
    res["variants"] = var


if __name__ == "__main__":
    sys.stdout.reconfigure(encoding="utf-8")
    main()
