"""Run the teacher's OurScheme jar (black box) on stdin text and print its output.

Usage: python ourscheme_teacher.py <project 1..4> [file]   (reads stdin if no file)
The "1\n" test-number line is prepended automatically unless --raw is given.
"""
import subprocess
import sys

REFERENCE_DIR = r"<reference-dir>"


def teacher_cmd(project: int):
    jar = "OurSchemeProj1.jar" if project == 1 else "OurSchemeProj2_4.jar"
    return ["java", "-cp", REFERENCE_DIR + "\\" + jar + ";" + REFERENCE_DIR + "\\ReferenceLib.jar", "OurSchemeProj1.Main"]


def run_teacher(project: int, text: str, timeout: float = 60) -> str:
    r = subprocess.run(teacher_cmd(project), input=text.encode("utf-8"), capture_output=True, timeout=timeout)
    return r.stdout.decode("utf-8", errors="replace").replace("\r", "")


if __name__ == "__main__":
    args = [a for a in sys.argv[1:] if a != "--raw"]
    raw = "--raw" in sys.argv
    proj = int(args[0])
    text = open(args[1], encoding="utf-8").read() if len(args) > 1 else sys.stdin.read()
    if not raw:
        text = "1\n" + text
    sys.stdout.reconfigure(encoding="utf-8")
    sys.stdout.write(run_teacher(proj, text))
