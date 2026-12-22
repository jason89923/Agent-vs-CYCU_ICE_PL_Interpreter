"""Locate the input line at which the teacher jar stops producing output (crash / hang).
usage: python find_crash.py <project> <input-file>"""
import sys
from ourc_common import run_teacher, norm

proj = int(sys.argv[1])
lines = open(sys.argv[2], encoding="utf-8").read().split("\n")
end = "Program exits..." if proj == 1 else "Our-C exited ..."
fin = "quit" if proj == 1 else "Done();"


def crashes(k):
    text = "\n".join(lines[:k]) + "\n;\n" + fin + "\n"
    return not norm(run_teacher(proj, text, timeout=20)).endswith(end)


lo, hi = 1, len(lines)
if not crashes(hi):
    print("no crash")
    sys.exit()
while lo < hi:
    mid = (lo + hi) // 2
    if crashes(mid):
        hi = mid
    else:
        lo = mid + 1
print("teacher fails once line %d is included:" % lo)
for i in range(max(1, lo - 4), lo + 1):
    print("%4d| %s" % (i, lines[i - 1]))
