"""Ad-hoc black-box probe of the teacher jars.
usage: python probe.py <project> <file-with-cases>
Cases separated by lines '#####'. Each case is the program text (test number line is prepended)."""
import sys
from concurrent.futures import ThreadPoolExecutor
from ourc_common import run_teacher

proj = int(sys.argv[1])
cases = open(sys.argv[2], encoding="utf-8").read().split("#####\n")
def go(c):
    return run_teacher(proj, "1\n" + c)
with ThreadPoolExecutor(8) as ex:
    outs = list(ex.map(go, cases))
for c, o in zip(cases, outs):
    print("=" * 30)
    print(c.rstrip("\n"))
    print("-" * 10)
    print(o.rstrip("\n"))
