"""Shared paths, subject registry, process execution and output normalisation for the campaign."""
import hashlib
import json
import os
import re
import subprocess
import sys

CAMPAIGN = os.path.dirname(os.path.abspath(__file__))
BUILD = os.path.join(CAMPAIGN, "build")
INPUTS = os.path.join(CAMPAIGN, "inputs")
RESULTS = os.path.join(CAMPAIGN, "results")
PAL_EXP = r"C:\pal_exp"
TOOLS = r"C:\pal_exp\verify\tools"
CORPUS = r"C:\pal_exp\verify\corpus\pal_cases.json"
REFERENCE_DIR = r"<reference-dir>"
GXX = (r"C:\Users\jason-lc.ho\AppData\Local\Microsoft\WinGet\Packages"
       r"\BrechtSanders.WinLibs.POSIX.UCRT_Microsoft.Winget.Source_8wekyb3d8bbwe\mingw64\bin\g++.exe")
LINUX = os.name != "nt"   # True inside the docker container (bulk screening and minimization)
SPEC_EXE = {
    "OurScheme": r"C:\pal_exp\verify\spec\OurScheme\.lake\build\bin\ourscheme_spec.exe",
    "OurC": r"C:\pal_exp\verify\spec\OurC\.lake\build\bin\ourc_spec.exe",
}
if LINUX:
    # the unmodified spec sources rebuilt with the same Lean toolchain (v4.37.1) in the container;
    # validated against the Windows binaries on all stored inputs (README)
    SPEC_EXE = {"OurScheme": "/work/spec/OurScheme/.lake/build/bin/ourscheme_spec",
                "OurC": "/work/spec/OurC/.lake/build/bin/ourc_spec"}
    REFERENCE_DIR = os.path.join(CAMPAIGN, "build", "reference")
LANGS = ["OurScheme", "OurC"]
PROJECTS = [1, 2, 3, 4]
_BASE = ["opus-doc", "opus-nodoc", "gpt-doc", "gpt-nodoc", "deepseek-doc", "deepseek-nodoc"]
DEFAULT_EXPS = _BASE + [e + "-r2" for e in _BASE] + [e + "-r3" for e in _BASE]
TIMEOUT = 10.0

sys.path.insert(0, TOOLS)


def teacher_cmd(lang, project):
    lib = os.path.join(REFERENCE_DIR, "ReferenceLib.jar")
    if lang == "OurScheme":
        jar = "OurSchemeProj1.jar" if project == 1 else "OurSchemeProj2_4.jar"
        main = "OurSchemeProj1.Main"
    else:
        jar, main = {1: ("OurCProject1.jar", "OurCProject_1.Main"),
                     2: ("OurCProject2.jar", "OurCProject2.Main"),
                     3: ("OurCProject3.jar", "OurCProject3.Main"),
                     4: ("OurCProject4.jar", "OurCProject4LL.Main")}[project]
    return ["java", "-Xss1m", "-XX:TieredStopAtLevel=1", "-Xshare:auto", "-cp",
            os.path.join(REFERENCE_DIR, jar) + os.pathsep + lib, main]


def load_subjects():
    with open(os.path.join(BUILD, "subjects.json"), encoding="utf-8") as f:
        return json.load(f)


def subject_cmd(subjects, sid, lang, project, platform=None):
    """Command line of a subject for a language and project level (None if not built)."""
    if sid == "teacher":
        return teacher_cmd(lang, project)
    s = subjects[sid]["langs"].get(lang)
    if not s or not s.get("ok"):
        return None
    exe = s["binaries"].get(str(project))
    if not exe:
        return None
    if platform is None:
        platform = "linux" if LINUX else "win"
    if platform == "linux":
        rel = exe.replace("/", "\\").split("\\build\\", 1)[1].replace("\\", "/")
        exe = "/work/" + rel[:-4] + ".linux"
    return [exe] + s.get("args", {}).get(str(project), [])


def run(cmd, text, timeout=TIMEOUT):
    """Run a command with stdin text. Returns dict(out, err, rc, status) where status is
    ok | crash (nonzero exit / signal) | timeout."""
    try:
        p = subprocess.run(cmd, input=text.encode("utf-8"), capture_output=True, timeout=timeout,
                           creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0))
        out = p.stdout.decode("utf-8", errors="replace")
        err = p.stderr.decode("utf-8", errors="replace")
        return {"out": out, "err": err[-2000:], "rc": p.returncode,
                "status": "ok" if p.returncode == 0 else "crash"}
    except subprocess.TimeoutExpired as e:
        out = (e.stdout or b"").decode("utf-8", errors="replace")
        return {"out": out, "err": "TIMEOUT", "rc": None, "status": "timeout"}


def norm(s):
    """CR-LF and trailing white space (per line and at the end of the output) only."""
    s = s.replace("\r\n", "\n").replace("\r", "\n")
    return "\n".join(l.rstrip() for l in s.split("\n")).rstrip()


def strip_prompt(s):
    s = s.rstrip()
    return s[:-1].rstrip() if s.endswith(">") else s


def sha(s):
    return hashlib.sha1(s.encode("utf-8", errors="replace")).hexdigest()[:16]


# ---------------------------------------------------------------- comparison with the spec

NRV = re.compile(r"ERROR \(unbound (parameter|test-condition|condition)\)")
TEACHER_EXC = re.compile(r"Exception|Error|at [\w$.]+\(")


def ourc_eof_before_end(project, s_out):
    """The spec session ended at end of input before 'quit' / 'Done();' was executed.
    OurC-Proj1 p.10 item 2: 'EOF only comes after a (valid) quit'; the Proj2-4 documents never
    show input ending before Done().  Such endings are treated like UNSPECIFIED (prefix only)."""
    end = "Program exits..." if project == 1 else "Our-C exited ..."
    return end not in s_out[-200:]


FUEL = "ERROR (evaluation too deep for the specification)"
BANNER = re.compile(r"\[\[\[\[\[=+ ERROR-WARNING -+ >>>>>>>(-?\d+\.\d+)<<<<<< -+ ERROR-WARNING =+\]\]\]\]\]")


def normative(lang, project, spec):
    """(normative spec output, is_prefix).  Only a prefix is normative when
      * OurC: the spec reports UNSPECIFIED (exit 3) or the input ends before quit / Done();
      * OurScheme: the spec ran out of its evaluation fuel (a limit of the specification, not of
        the documents) - everything from that top-level form on is ignored."""
    s = norm(spec["out"])
    if lang == "OurC" and (spec["rc"] == 3 or ourc_eof_before_end(project, s)):
        return strip_prompt(s), True
    if lang == "OurScheme" and FUEL in s:
        return strip_prompt(s[:s.index(FUEL)]), True
    return s, False


def is_unspecified(lang, project, spec):
    return normative(lang, project, spec)[1]


def banner_regex(text):
    """OurScheme near-half FLOATs: the spec prints the teacher's ERROR-WARNING banner (README
    decision 2: the documents allow C printf and Java String.format, which round such values
    differently).  A subject may print the banner or the value rounded either way."""
    from decimal import Decimal, ROUND_HALF_UP, ROUND_HALF_DOWN
    parts = BANNER.split(text)
    rx = ""
    for i, part in enumerate(parts):
        if i % 2 == 0:
            rx += re.escape(part)
        else:
            v = Decimal(part)
            alts = {str(v.quantize(Decimal("0.001"), rounding=r)) for r in (ROUND_HALF_UP, ROUND_HALF_DOWN)}
            alts |= {x[1:] for x in alts if x.startswith("-0.000")}
            alts.add(BANNER.sub(lambda m: m.group(0), "[[[[[============== ERROR-WARNING --------------- >>>>>>>"
                                + part + "<<<<<< --------------- ERROR-WARNING ==============]]]]]"))
            rx += "(?:" + "|".join(re.escape(x) for x in sorted(alts)) + ")"
    return rx


def same_output(lang, project, spec, o):
    exp, prefix = normative(lang, project, spec)
    if (o.startswith(exp) if prefix else o == exp):
        return True
    if lang == "OurScheme" and "ERROR-WARNING" in exp:
        rx = re.compile(banner_regex(exp), re.S)
        return bool(rx.match(o) if prefix else rx.fullmatch(o))
    return False


def compare(lang, project, spec, subj):
    """Compare a subject run with the spec run.
    Returns (verdict, detail) where verdict is one of
      agree, agree-unspecified (only a prefix of the spec output is normative and the subject
      agrees on it), excluded-level (OurScheme P2 nested 'no return value' wording, see README),
      differ, crash, crash-silent (nonzero exit, identical output), timeout."""
    o = norm(subj["out"])
    exp, unspecified = normative(lang, project, spec)
    same = same_output(lang, project, spec, o)
    if not same and lang == "OurScheme" and project == 2 and not unspecified:
        # Proj2 documents only show 'no return value' at the top level; the spec uses the
        # Proj3 wording for nested no-value results.  Accept the Proj2 wording.
        if same_output(lang, project, {"out": NRV.sub("ERROR (no return value)", exp), "rc": 0}, o):
            return "excluded-level", None
    if unspecified and same:
        return "agree-unspecified", None
    if unspecified and subj["status"] in ("timeout", "crash") and exp.startswith(o):
        # the subject died / hung (its buffered output may be lost) without contradicting the
        # normative prefix: nothing documented is violated
        return "agree-unspecified", None
    if subj["status"] == "timeout":
        return "timeout", None
    if subj["status"] == "crash":
        # nonzero exit: with identical output it is only reported (crash-silent)
        return ("crash-silent" if same else "crash"), None
    if same:
        return "agree", None
    return "differ", None


def line_eq(x, y):
    if x == y:
        return True
    return "ERROR-WARNING" in x and re.fullmatch(banner_regex(x), y) is not None


def first_diff(exp, subj_out, unspecified=False):
    """(line number, expected line, actual line) of the first differing output line; `exp` is the
    normative spec output (see normative())."""
    a = exp.split("\n")
    b = norm(subj_out).split("\n")
    for i in range(max(len(a), len(b))):
        x = a[i] if i < len(a) else "<EOF>"
        y = b[i] if i < len(b) else "<EOF>"
        if unspecified and i == len(a) - 1 and y.startswith(x):
            continue
        if unspecified and i >= len(a):
            return None
        if not line_eq(x, y):
            return i, x, y
    return None
