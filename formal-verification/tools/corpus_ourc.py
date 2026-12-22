"""Run the spec on all OurC corpus cases (optionally one project) and report mismatches.
usage: python corpus_ourc.py [project] [-v]"""
import sys, difflib
from ourc_common import *

proj = int(sys.argv[1]) if len(sys.argv) > 1 and sys.argv[1].isdigit() else None
verbose = "-v" in sys.argv
ok = tot = 0
for c in load_cases():
    if proj and c["project"] != proj:
        continue
    tot += 1
    s = run_spec(c["project"], c["input"])
    exp = clean_answer(c["answer"])
    if norm(s) == norm(exp):
        ok += 1
    else:
        print("FAIL P%d Q%d T%d" % (c["project"], c["question"], c["test_no"]))
        if verbose:
            for l in list(difflib.unified_diff(norm(exp).split("\n"), norm(s).split("\n"), "expected", "spec", lineterm="", n=1))[:40]:
                print("   ", l)
print("%d/%d corpus cases pass" % (ok, tot))
