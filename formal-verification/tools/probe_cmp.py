"""Compare spec vs teacher on the hand-written probe files (spec/OurC/probes/p<N>*.txt).
usage: python probe_cmp.py [glob]"""
import sys, glob, os, difflib
from concurrent.futures import ThreadPoolExecutor
from ourc_common import *

pat = sys.argv[1] if len(sys.argv) > 1 else "p*.txt"
files = sorted(glob.glob(os.path.join(SPEC_DIR, "probes", pat)))
jobs = []
for f in files:
    proj = int(os.path.basename(f)[1])
    for c in open(f, encoding="utf-8").read().split("#####\n"):
        jobs.append((f, proj, "1\n" + c))

def go(j):
    f, proj, inp = j
    return run_teacher(proj, inp), run_spec(proj, inp)

with ThreadPoolExecutor(8) as ex:
    res = list(ex.map(go, jobs))
same = 0
for (f, proj, inp), (t, s) in zip(jobs, res):
    if norm(t) == norm(s):
        same += 1
        continue
    print("=" * 20, os.path.basename(f), "P%d" % proj)
    print(inp[2:].rstrip())
    print("-" * 10)
    for l in difflib.unified_diff(norm(t).split("\n"), norm(s).split("\n"), "teacher", "spec", lineterm="", n=1):
        print("   ", l)
print("%d/%d probe cases identical" % (same, len(jobs)))
