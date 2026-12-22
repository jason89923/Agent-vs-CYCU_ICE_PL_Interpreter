"""Reproduce the whole campaign from scratch (fixed seeds).

  python campaign.py                       # everything with the defaults used for the paper
  python campaign.py --exps opus-doc-r2,gpt-doc-r2 --keep   # add later repetitions (subjects are
                                                           # discovered/built, only new runs executed)
  python campaign.py --discover            # every finished experiment under C:\\pal_exp

Steps: build.py (subjects) -> check_corpus.py (sanity: visible judge cases) -> TeacherHarness
compile -> run.py (inputs; spec + teacher on Windows; C++ subjects in the Linux container;
re-classification) -> teacher.py --validate (harness vs. separate JVMs) -> validate_linux.py
(Linux spec rebuild and teacher vs. Windows) -> analyze.py (minimization in the container,
root causes, re-verification on the Windows builds, findings.json, findings_summary.md,
supplementary_tests).
"""
import argparse
import os
import shutil
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))


def sh(args):
    print(">>", " ".join(args), flush=True)
    subprocess.run(args, cwd=HERE, check=True)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--exps", default=None, help="comma separated experiment ids (default: the 6 configurations "
                    "x 3 repetitions, common.DEFAULT_EXPS)")
    ap.add_argument("--discover", action="store_true")
    ap.add_argument("--n-random", type=int, default=2500)
    ap.add_argument("--no-small", action="store_true")
    ap.add_argument("--keep", action="store_true", help="keep results\\campaign.db and minimization cache")
    ap.add_argument("--jobs", type=int, default=10)
    ap.add_argument("--certify", action="store_true",
                    help="submit every built source variant to the PAL judge (judge_cert.py; needs the judge API)")
    a = ap.parse_args()
    py = sys.executable
    if not a.keep:
        for p in ("results", "build", "supplementary_tests"):
            shutil.rmtree(os.path.join(HERE, p), ignore_errors=True)
    b = [py, "build.py"]
    if a.discover:
        b.append("--discover")
    elif a.exps:
        b += ["--exps", a.exps]
    sh(b)
    sh([py, "check_corpus.py"])
    sh(["javac", "-d", "harness", os.path.join("harness", "TeacherHarness.java")])
    r = [py, "run.py", "--n-random", str(a.n_random), "--jobs", str(a.jobs), "--phase", "win,docker,reclassify"]
    if a.no_small:
        r += ["--no-small", "--kinds", "random"]
    sh(r)
    sh([py, "teacher.py", "--validate"])
    sh([py, "validate_linux.py"])
    if a.certify:
        sh([py, "judge_cert.py"])
    sh([py, "analyze.py"])
    sh([py, "new_teacher_devs.py"])


if __name__ == "__main__":
    main()
