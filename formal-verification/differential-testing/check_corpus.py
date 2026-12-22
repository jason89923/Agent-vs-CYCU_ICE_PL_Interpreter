"""Sanity check of the builds: run every subject (and the spec and the teacher) on the visible
judge cases (pal_cases.json) of its language / project level.  Writes build\\corpus_check.json."""
import json
import os
from concurrent.futures import ThreadPoolExecutor

from common import BUILD, CORPUS, SPEC_EXE, load_subjects, norm, run, subject_cmd


def main():
    subjects = load_subjects()
    cases = json.load(open(CORPUS, encoding="utf-8"))
    sids = list(subjects) + ["teacher", "spec"]
    jobs = []
    for i, c in enumerate(cases):
        for sid in sids:
            jobs.append((i, c, sid))

    def one(j):
        i, c, sid = j
        if sid == "spec":
            cmd = [SPEC_EXE[c["lang"]], str(c["project"])]
        else:
            cmd = subject_cmd(subjects, sid, c["lang"], c["project"])
        if cmd is None:
            return sid, c, None
        r = run(cmd, c["input"], timeout=30)
        return sid, c, norm(r["out"]) == norm(c["answer"])

    res = {}
    with ThreadPoolExecutor(8) as ex:
        for sid, c, ok in ex.map(one, jobs):
            k = "%s|%s|P%d" % (sid, c["lang"], c["project"])
            a = res.setdefault(k, [0, 0, []])
            a[1] += 1
            if ok:
                a[0] += 1
            else:
                a[2].append("Q%s" % c["question"])
    for k in sorted(res):
        print("%-40s %d/%d %s" % (k, res[k][0], res[k][1], " ".join(res[k][2])))
    json.dump(res, open(os.path.join(BUILD, "corpus_check.json"), "w"), indent=1)


if __name__ == "__main__":
    main()
