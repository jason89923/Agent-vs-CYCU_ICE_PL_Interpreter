"""Signatures and categories of disagreements, and known teacher deviations."""
import re

from common import first_diff, normative, norm, strip_prompt

NUM = re.compile(r"[-+]?(\d+\.\d*|\.\d+|\d+)")
STR = re.compile(r'"[^"]*"')
QUOTED = re.compile(r"'[^']*'")
WORD = re.compile(r"[A-Za-z_][A-Za-z0-9_]*")
SCHEME_ERR = re.compile(r"ERROR \(([^)]*)\)|ERROR :|ERROR-WARNING")
OURC_ERR_KINDS = ["unrecognized token", "unexpected token", "undefined identifier", "Unrecognized token",
                  "Unexpected token", "Undefined identifier", "Error"]
KEEP_WORDS = {"ERROR", "Line", "unexpected", "token", "undefined", "identifier", "unrecognized", "with",
              "first", "char", "Definition", "of", "New", "definition", "entered", "Statement", "executed",
              "Value", "Our", "C", "exited", "Program", "exits", "Welcome", "to", "OurScheme",
              "Thanks", "for", "using", "defined", "environment", "cleaned", "procedure", "nil", "t",
              "true", "false", "Error", "Undefined", "Unexpected", "Unrecognized", "Verbose", "mode", "is",
              "ON", "OFF", "quote", "lambda", "error", "object", "Column", "atom", "expected", "when",
              "no", "more", "input", "END", "OF", "FILE", "encountered", "Infinity", "NaN"}


def shape(line):
    """Abstract an output line: keep error kinds and fixed message words, replace values."""
    if line is None:
        return "<NONE>"
    if line in ("<EOF>",):
        return line
    m = SCHEME_ERR.search(line)
    if m:
        return PRIM_ERR.sub(r"ERROR (P with incorrect argument type)", m.group(0))
    for k in OURC_ERR_KINDS:
        if k in line:
            return k
    s = STR.sub('"~"', line)
    s = QUOTED.sub("'~'", s)
    s = WORD.sub(lambda x: x.group(0) if x.group(0) in KEEP_WORDS else "I", s)
    s = NUM.sub(lambda x: "#.#" if "." in x.group(0) else "#", s)
    s = re.sub(r"\s+", " ", s).strip()
    return s[:80]


PRIM_ERR = re.compile(r"ERROR \((\S+) with incorrect argument type\)")
OURC_LINE = re.compile(r"Line (\d+) :")


def error_detail(e, a):
    """What differs between two error lines of the same kind: line number, the colon before the
    quoted item, the primitive name, or the reported item."""
    d = []
    le, la = OURC_LINE.search(e), OURC_LINE.search(a)
    if le and la and le.group(1) != la.group(1):
        d.append("line")
    elif bool(le) != bool(la):
        d.append("line-format")
    ce = re.search(r"(token|identifier|char) :", e) is not None
    ca = re.search(r"(token|identifier|char) :", a) is not None
    if ce != ca:
        d.append("colon")
    pe, pa = PRIM_ERR.search(e), PRIM_ERR.search(a)
    if pe and pa and pe.group(1) != pa.group(1):
        d.append("primitive")
    ie, ia = e.rsplit(":", 1)[-1].strip(" '"), a.rsplit(":", 1)[-1].strip(" '")
    if not d and ie != ia:
        d.append("item")
    return ",".join(d) or "other"


def is_error_line(line):
    if line is None or line == "<EOF>":
        return False
    if SCHEME_ERR.search(line):
        return True
    return any(k in line for k in OURC_ERR_KINDS)


COARSE_KW = ["New definition of", "Definition of", "Statement executed", "Program exits", "Our-C exited",
             "Our-C running", "Program starts", "defined", "environment cleaned", "Thanks for using", "Welcome to"]


def coarse(line):
    """Coarse kind of an output line (pre-minimization grouping)."""
    if line is None or line == "":
        return "NONE"
    if line == "<EOF>":
        return "EOF"
    m = SCHEME_ERR.search(line)
    if m:
        return m.group(0)
    for k in OURC_ERR_KINDS:
        if k in line:
            return k
    if line.strip() in ("", ">"):
        return "PROMPT"
    for k in COARSE_KW:
        if k in line:
            return k
    return "VALUE"


def signature(lang, spec, subj, verdict, project):
    """(sig, line_no, expected_line, actual_line) of a non-agreeing run."""
    exp, unspecified = normative(lang, project, spec)
    fd = first_diff(exp, subj["out"], unspecified)
    if fd is None:
        ln, e, a = -1, "", ""
    else:
        ln, e, a = fd
    if verdict == "timeout":
        sig = "HANG|" + shape(e)
    elif verdict in ("crash", "crash-silent"):
        sig = "CRASH|" + shape(e)
    else:
        se, sa = shape(e), shape(a)
        sig = se + " => " + sa
        if se == sa and is_error_line(e) and is_error_line(a):
            sig += " [%s]" % error_detail(e, a)
    return sig, ln, e, a


def category(lang, verdict, spec_out, subj_out, exp_line, act_line):
    if verdict == "timeout":
        return "hang"
    if verdict in ("crash", "crash-silent"):
        return "crash"
    if re.sub(r"\s+", "", norm(spec_out)) == re.sub(r"\s+", "", norm(subj_out)):
        return "wrong format"
    ee, ae = is_error_line(exp_line), is_error_line(act_line)
    if ee and ae:
        return "wrong error message"
    if ae and not ee:
        if re.search(r"unbound symbol|undefined identifier|Undefined identifier|unexpected token|Unexpected token"
                     r"|attempt to apply non-function|unrecognized token|Unrecognized token", act_line or ""):
            return "missing feature"
        return "wrong error message"
    if ee and not ae:
        return "other"  # missing error detection
    if exp_line and act_line and re.sub(r"\s+", "", exp_line) == re.sub(r"\s+", "", act_line):
        return "wrong format"
    return "wrong value"


# ------------------------------------------------------------------ known teacher deviations
QUIRK_TOK = re.compile(r"(?<![^\s()'])([+-]?(NaN|Infinity|(\d+\.?\d*|\.\d+)([eE][+-]?\d+)?[fFdD]?)|[+-][+-]\d\S*)(?![^\s()])")
STD_NUM = re.compile(r"^[+-]?(\d+|\d+\.\d*|\.\d+)$")


def teacher_known_deviation(lang, project, text, spec, teacher):
    """Name of the documented teacher deviation that explains a teacher disagreement (or None)."""
    err = teacher.get("err") or ""
    t, s = norm(teacher["out"]), norm(spec["out"])
    if lang == "OurScheme":
        if "atom-type of" in err:
            return "D4"
        if "Should not be called" in err:
            return "D5"
        if "StackOverflowError" in err:
            return "D6"
        for m in QUIRK_TOK.finditer(text):
            if not STD_NUM.match(m.group(1)):
                return "D1"
        if "StackOverflowError" in (teacher.get("err_head") or ""):
            return "D6"
        if "number->string" in text:
            return "D3?"
        if re.search(r"\(\s*define\s*\(\s*[^()]*\b(car|cdr|cons|list|eval|not|and|or|if|cond|begin|define|quote|lambda|let|exit|write|read|atom\?)\b", text):
            return "D2?"
        return None
    import diff_ourc as DC
    cls = DC.classify(project, teacher["out"], spec["out"], spec["rc"])
    if cls not in ("disagree", "unspecified-prefix-differs"):
        return cls
    body = text.partition("\n")[2]
    if project == 1 and re.search(r"(^|;)\s*[A-Za-z_]\w*\s*;", body, re.M):
        return "D-P1-ID-SEMI?"
    if project == 2 and re.search(r"[-+!]\s*[A-Za-z_]\w*\s*(\+\+|--)", body):
        return "D-P2-SIGN-PPMM?"
    if "boolean" in t and "bool" in s:
        return "D-LISTVAR-BOOLEAN?"
    if teacher["status"] != "ok" or "Exception" in err:
        return "teacher-crash (section C / D-P3-DOWHILE / D-P4-LISTFUNC-CALL / D-P4-RECURSION?)"
    if project == 1 and re.search(r"/\s*0", text):
        return "D-P1-DIV0?"
    return None


def coarse_sig(verdict, e, a):
    """Coarse signature (minimization predicate and pre-grouping): verdict class and the coarse kinds
    of the expected / actual first differing lines (+ what differs between two errors of one kind)."""
    v = {"crash-silent": "crash"}.get(verdict, verdict)
    if v != "differ":
        return "%s|%s" % (v, coarse(e))
    s = "%s => %s" % (coarse(e), coarse(a))
    if coarse(e) == coarse(a) and is_error_line(e) and is_error_line(a):
        s += " [%s]" % error_detail(e, a)
    return "differ|" + s


OURC_TOK = re.compile(r'"(?:\\.|[^"\\\n])*"?|\'(?:\\.|[^\'\\\n])*\'?|//[^\n]*|\s+|[A-Za-z_][A-Za-z_0-9]*|\d+\.?\d*|\.\d+|\S')


def ourc_done_misuse(text):
    """True if 'Done' occurs other than as a complete top-level statement 'Done ( ) ;' (the documents
    leave Done() in other positions unspecified; spec README, known limitations)."""
    body = text.partition("\n")[2]
    toks = [t for t in OURC_TOK.findall(body) if t.strip() and not t.startswith("//")]
    depth = 0
    for i, t in enumerate(toks):
        if t == "Done":
            prev = toks[i - 1] if i > 0 else ";"
            if depth != 0 or prev not in (";", "}") or toks[i + 1:i + 4] != ["(", ")", ";"]:
                return True
        if t in "({[":
            depth += 1
        elif t in ")}]":
            depth = max(0, depth - 1)
    return False


def unspecified_construct(lang, project, text, spec_out):
    """Reason why an input uses a construct the documents leave unspecified (findings excluded):
    OurC Done() accepted / executed other than as a top-level statement (an error reported at the
    token Done is documented behaviour and is not excluded)."""
    if lang == "OurC" and project >= 2 and ourc_done_misuse(text) and \
            not re.search(r"(token|identifier) :? ?'Done'", spec_out or ""):
        return "Done() not used as a top-level statement"
    return None
