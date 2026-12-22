"""Shared helpers for OurC verification: run the teacher jars / the Lean spec, load corpus."""
import json, os, re, subprocess

REFERENCE_DIR = r"<reference-dir>"
CORPUS = r"C:\pal_exp\verify\corpus\pal_cases.json"
SPEC_DIR = r"C:\pal_exp\verify\spec\OurC"
SPEC_EXE = os.path.join(SPEC_DIR, ".lake", "build", "bin", "ourc_spec.exe")

TEACHER_MAIN = {
    1: ("OurCProject1.jar", "OurCProject_1.Main"),
    2: ("OurCProject2.jar", "OurCProject2.Main"),
    3: ("OurCProject3.jar", "OurCProject3.Main"),
    4: ("OurCProject4.jar", "OurCProject4LL.Main"),
}

_TRAILER = re.compile(r"\n?--- [^\n]*/\d+ ---\s*$")


def clean_answer(ans: str) -> str:
    """Strip a PAL logging footer ('--- ... N/300 ---') if present (the corpus is now clean; no-op)."""
    return _TRAILER.sub("", ans)


def norm(out: str) -> str:
    """Judge comparison: trailing white space at the end of the output is ignored (Proj2 p.2)."""
    return out.replace("\r\n", "\n").rstrip()


def run_teacher(project: int, text: str, timeout=60) -> str:
    jar, main = TEACHER_MAIN[project]
    cp = os.path.join(REFERENCE_DIR, jar) + ";" + os.path.join(REFERENCE_DIR, "ReferenceLib.jar")
    try:
        p = subprocess.run(["java", "-cp", cp, main], input=text.encode("utf-8"),
                           capture_output=True, timeout=timeout)
        return p.stdout.decode("utf-8", errors="replace")
    except subprocess.TimeoutExpired as e:
        return (e.stdout or b"").decode("utf-8", errors="replace") + "\n<<TIMEOUT>>"


def run_spec(project: int, text: str, timeout=60) -> str:
    try:
        p = subprocess.run([SPEC_EXE, str(project)], input=text.encode("utf-8"),
                           capture_output=True, timeout=timeout)
        out = p.stdout.decode("utf-8", errors="replace")
        if p.returncode != 0:
            out += "\n<<EXIT %d>> %s" % (p.returncode, p.stderr.decode("utf-8", errors="replace")[:500])
        return out
    except subprocess.TimeoutExpired as e:
        return (e.stdout or b"").decode("utf-8", errors="replace") + "\n<<TIMEOUT>>"


def load_cases():
    d = json.load(open(CORPUS, encoding="utf-8"))
    return [x for x in d if x["lang"] == "OurC"]
