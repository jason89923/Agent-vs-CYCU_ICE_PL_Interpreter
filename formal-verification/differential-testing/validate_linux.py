"""Validate the Linux (container) spec binaries and teacher harness against the Windows results
stored in the database: every input for the spec, every 10th input for the teacher verdict.
Writes results\\linux_validation.json."""
import json
import os
import subprocess
import sqlite3
import sys

from common import RESULTS
from run import DB, DOCKER, ensure_container, unz


def main():
    ensure_container()
    c = sqlite3.connect(DB, timeout=120)
    rows = c.execute("SELECT i.iid, i.lang, i.project, i.text, s.rc, s.out, s.err, r.verdict FROM inputs i "
                     "JOIN spec s ON s.iid=i.iid LEFT JOIN runs r ON r.iid=i.iid AND r.subject='teacher' "
                     "ORDER BY i.iid").fetchall()
    xd = os.path.join(RESULTS, "xchg")
    os.makedirs(xd, exist_ok=True)
    tot = {"inputs": 0, "spec_same": 0, "teacher_checked": 0, "teacher_same": 0, "spec_mismatch": [],
           "teacher_mismatch": []}
    chunk = 8000
    for k in range(0, len(rows), chunk):
        with open(os.path.join(xd, "val.jsonl"), "w", encoding="utf-8") as h:
            for j, (iid, lang, p, text, rc, out, err, tv) in enumerate(rows[k:k + chunk]):
                d = {"iid": iid, "lang": lang, "project": p, "text": text,
                     "spec": {"rc": rc, "out": unz(out), "err": err, "status": "ok"}}
                if (k + j) % 10 == 0 and tv:
                    d["teacher_verdict"] = tv
                h.write(json.dumps(d) + "\n")
        subprocess.run(["docker", "exec", DOCKER, "sh", "-c", "ulimit -s 262144; cd /c && python3 docker_runner.py "
                        "specval /c/results/xchg/val.jsonl /c/results/xchg/valout.jsonl 8"], check=True)
        for l in open(os.path.join(xd, "valout.jsonl"), encoding="utf-8"):
            r = json.loads(l)
            tot["inputs"] += 1
            tot["spec_same"] += r["spec_same"]
            if not r["spec_same"]:
                tot["spec_mismatch"].append(r["iid"])
            if "teacher_same" in r:
                tot["teacher_checked"] += 1
                tot["teacher_same"] += r["teacher_same"]
                if not r["teacher_same"]:
                    tot["teacher_mismatch"].append([r["iid"], r["teacher_verdict_linux"]])
        print({k2: (v if not isinstance(v, list) else len(v)) for k2, v in tot.items()}, flush=True)
    json.dump(tot, open(os.path.join(RESULTS, "linux_validation.json"), "w"), indent=1)


if __name__ == "__main__":
    sys.stdout.reconfigure(encoding="utf-8")
    main()
