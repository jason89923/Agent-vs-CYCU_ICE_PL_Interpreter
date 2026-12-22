"""Differential testing of the OurScheme Lean specification.

(a) runs the spec on every OurScheme case of pal_cases.json and compares with the judge answer;
    also runs the hand-written probes (spec/OurScheme/tests/probes, compared with the teacher),
    the documented-deviation illustrations (tests/deviations) and a FLOAT printing check
    against Java's String.format (tools/ourscheme_javafmt);
(b) generates random OurScheme programs (grammar based) and compares the spec with the
    teacher's reference jar (Proj1 jar for project 1, Proj2_4 jar for projects 2-4).

Usage:
    python diff_ourscheme.py [--corpus-only] [--n1 N] [--n2 N] [--seed S] [--jobs J]
                             [--no-shrink] [--report FILE]

Every disagreement is saved under C:\\pal_exp\\verify\\spec\\OurScheme\\disagreements\\ as
<name>.in (stdin given to both programs), <name>.spec.out, <name>.teacher.out, <name>.diff.
"""
import argparse
import concurrent.futures as cf
import difflib
import json
import os
import random
import re
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from ourscheme_teacher import teacher_cmd  # noqa: E402

SPEC_DIR = r"C:\pal_exp\verify\spec\OurScheme"
SPEC_EXE = os.path.join(SPEC_DIR, ".lake", "build", "bin", "ourscheme_spec.exe")
CORPUS = r"C:\pal_exp\verify\corpus\pal_cases.json"
DIS_DIR = os.path.join(SPEC_DIR, "disagreements")


def norm(s: str) -> str:
    """Judge comparison: line-enter style and trailing white space of the whole output are
    irrelevant (OurSchemeProj1.md p.18)."""
    return s.replace("\r", "").rstrip()


def run_spec(project: int, text: str) -> str:
    r = subprocess.run([SPEC_EXE, str(project)], input=text.encode("utf-8"),
                       capture_output=True, timeout=120)
    return r.stdout.decode("utf-8", errors="replace")


def run_teacher_full(project: int, text: str):
    try:
        r = subprocess.run(teacher_cmd(project), input=text.encode("utf-8"),
                           capture_output=True, timeout=120)
    except subprocess.TimeoutExpired:
        return "", "TIMEOUT"
    return r.stdout.decode("utf-8", errors="replace"), r.stderr.decode("utf-8", errors="replace")


# --------------------------------------------------------------------------- corpus

def corpus_cases():
    with open(CORPUS, encoding="utf-8") as f:
        data = json.load(f)
    for x in data:
        if x["lang"] != "OurScheme":
            continue
        ans = x["answer"]
        i = ans.rfind("\n--- ")  # the judge page appends a submission-budget line
        if i >= 0 and "---" in ans[i + 5:]:
            ans = ans[:i]
        yield x, ans


def run_corpus(report):
    total = ok = 0
    fails = []
    for x, ans in corpus_cases():
        total += 1
        out = run_spec(x["project"], x["input"])
        name = f"corpus_p{x['project']}_q{x['question']}"
        if norm(out) == norm(ans):
            ok += 1
        else:
            fails.append(name)
            save_disagreement(name, x["input"], out, ans, "judge")
    report.append(f"corpus: {ok}/{total} OurScheme judge cases pass" +
                  (f"  (failing: {', '.join(fails)})" if fails else ""))
    return ok, total


# --------------------------------------------------------------------------- generators

# Tokens on which the teacher jar deviates from the documents (see TEACHER_DEVIATIONS.md):
# Java-style numbers (1e5, 1d, 1f, Infinity, NaN, 0x..), and "++1"-style double signs.
QUIRK = re.compile(r"^[+-]?(NaN|Infinity|(\d+\.?\d*|\.\d+)([eE][+-]?\d+)?[fFdD]?)$|^[+-][+-]\d")
STD_NUM = re.compile(r"^[+-]?(\d+|\d+\.\d*|\.\d+)$")


def is_quirk(tok: str) -> bool:
    return bool(QUIRK.match(tok)) and not STD_NUM.match(tok)


SYM_CHARS = "abcdefghijklmnopqrstuvwxyzABCXYZ!?*-+/<>=_%$&@^~:.#0123456789"


class G:
    def __init__(self, rnd: random.Random):
        self.r = rnd

    def choice(self, xs):
        return self.r.choice(xs)

    def chance(self, p):
        return self.r.random() < p

    # ---------------- lexical atoms
    def int_tok(self):
        k = self.r.random()
        if k < 0.6:
            n = self.r.randint(0, 120)
        elif k < 0.8:
            n = self.r.randint(0, 100000)
        elif k < 0.9:
            n = self.choice([2147483647, 2147483648, 2147483646, 99999999999, 65536, 46341])
        else:
            n = self.r.randint(0, 9)
        s = str(n)
        if self.chance(0.1):
            s = "0" + s
        return self.choice(["", "", "", "+", "-"]) + s

    def float_tok(self):
        a = str(self.r.randint(0, 999)) if self.chance(0.8) else ""
        b = "".join(self.choice("0123456789") for _ in range(self.r.randint(0 if a else 1, 6)))
        if not a and not b:
            b = "5"
        return self.choice(["", "", "+", "-"]) + a + "." + b

    def symbol_tok(self):
        k = self.r.random()
        if k < 0.5:
            s = self.choice(["a", "b", "x", "y", "foo", "bar", "Hello", "hi!", "a.b", "3.25a",
                             "#fa", "a#f", "#tt", "-.", "+.", "...", "..", "-", "+", "NIL", "T",
                             "#T", "nIL", "?", "@$%--3", "1+", "-a", "a-b-c", "x1", "ab;",
                             "exit", "else", "quote", "car", "lambda", "1.2.3", "++", "--",
                             "+-1", "-+1", "+++1", "#", "#g", "t1", "nil1", "\\", "a\\b"])
        else:
            s = "".join(self.choice(SYM_CHARS) for _ in range(self.r.randint(1, 6)))
        if s.endswith(";"):
            s = s[:-1] or "s"
        if is_quirk(s) or s == "":
            s = "s" + s
        return s

    def string_tok(self):
        parts = []
        for _ in range(self.r.randint(0, 6)):
            k = self.r.random()
            if k < 0.5:
                parts.append(self.choice(["Hi", "a b", " ", "(1 . 2)", "x", "There", ";", "'",
                                          "@#$", "  ", "tab\there", "()"]))
            elif k < 0.8:
                parts.append(self.choice(["\\n", "\\t", "\\\"", "\\\\", "\\a", "\\q", "\\ ",
                                          "\\'", "\\\\n", "\\\\\\\""]))
            else:
                parts.append(self.choice("abcXYZ019.,!?"))
        return '"' + "".join(parts) + '"'

    def atom_tok(self):
        k = self.r.random()
        if k < 0.25:
            return self.int_tok()
        if k < 0.45:
            return self.float_tok()
        if k < 0.65:
            return self.symbol_tok()
        if k < 0.8:
            return self.string_tok()
        return self.choice(["t", "#t", "nil", "#f", "()", "( )", "(\n)", "(;c\n)"])

    def ws(self):
        k = self.r.random()
        if k < 0.6:
            return " "
        if k < 0.75:
            return self.choice(["  ", "\t", " \t "])
        if k < 0.9:
            return "\n" + " " * self.r.randint(0, 4)
        return " ;" + self.choice(["c", " comment (", " \"x", " '", ""]) + "\n"

    def sep_ws(self):
        # white space that may be omitted next to parentheses
        return self.ws() if self.chance(0.7) else ""

    # ---------------- S-expression text (project 1)
    def sexp(self, depth):
        k = self.r.random()
        if depth <= 0 or k < 0.4:
            return self.atom_tok()
        if k < 0.55:
            return "'" + self.sep_ws() * self.chance(0.2) + self.sexp(depth - 1)
        n = self.r.randint(1, 4)
        items = [self.sexp(depth - 1) for _ in range(n)]
        s = "(" + self.sep_ws()
        s += self.ws().join(items)
        if self.chance(0.3):
            s += self.ws() + "." + self.ws() + self.sexp(depth - 1)
        s += self.sep_ws() + ")"
        return s

    def broken(self):
        k = self.r.random()
        if k < 0.15:
            return ")"
        if k < 0.3:
            return "."
        if k < 0.45:
            return "(1 . 2 3)"
        if k < 0.55:
            return "(" + self.sexp(1) + " . " + self.sexp(1) + " . 4)"
        if k < 0.65:
            return "( . 3)"
        if k < 0.75:
            return '(1 "unclosed string'
        if k < 0.85:
            return "(a b . )"
        if k < 0.9:
            return "'" + ")"
        return '"abc\\"'

    def program1(self):
        forms = []
        for _ in range(self.r.randint(5, 40)):
            if self.chance(0.15):
                forms.append(self.broken())
            else:
                forms.append(self.sexp(self.r.randint(0, 4)))
        text = ""
        for f in forms:
            text += f
            text += self.choice([" ", "\n", "\n", "\n", "  ;comment\n", "\n\n", " ", "\t"])
        end = self.r.random()
        if end < 0.5:
            text += self.choice(["(exit)", "( exit )", "(exit . nil)", "(exit\n)", "(exit 0)\n(exit)"])
            if self.chance(0.3):
                text += "\n(junk after exit"
        elif end < 0.7:
            text += "(1 (2 "   # EOF in the middle of an S-expression
        elif end < 0.8:
            text += '"no close'
        elif end < 0.9:
            text += "; trailing comment"
        return "1\n" + text + ("\n" if self.chance(0.7) else "")


# ---------------------------------------------------------------- project 2-4 programs

NUM_FUNS = ["+", "-", "*", "/"]
CMP_FUNS = [">", ">=", "<", "<=", "="]
STR_FUNS = ["string-append", "string>?", "string<?", "string=?"]
PREDS = ["atom?", "pair?", "list?", "null?", "integer?", "real?", "number?", "string?",
         "boolean?", "symbol?", "error-object?"]
ALL_FUNS = ["cons", "list", "car", "cdr", "not", "eqv?", "equal?", "write", "display-string",
            "newline", "symbol->string", "number->string", "create-error-object", "eval",
            "verbose?", "verbose"] + NUM_FUNS + CMP_FUNS + STR_FUNS + PREDS


class G2(G):
    def __init__(self, rnd):
        super().__init__(rnd)
        self.globals = ["a", "b"]
        self.funcs = {}      # name -> number of params
        self.no_value_funcs = []

    def var(self, scope):
        pool = list(scope) + self.globals
        if self.chance(0.07):
            return self.choice(["undefinedVar", "zz", "CONS", "Car"])
        return self.choice(pool) if pool else "a"

    def num(self):
        if self.chance(0.75):
            return self.choice(["0", "1", "2", "3", "5", "10", "-4", "100", "7"]) if self.chance(0.7) else self.int_tok()
        return self.float_tok()

    def quoted(self, depth):
        return "'" + self.sexp(depth)

    def datum(self, depth):
        k = self.r.random()
        if k < 0.3:
            return self.num()
        if k < 0.45:
            return self.string_tok()
        if k < 0.6:
            return "'" + self.choice(["a", "b", "abc", "x", "Hi", "nil", "#t", "()"])
        if k < 0.8:
            return "'" + self.sexp(min(depth, 3))
        return self.choice(["#t", "nil", "#f", "()", "t"])

    def expr(self, depth, scope):
        if depth <= 0:
            k = self.r.random()
            if k < 0.5:
                return self.datum(0)
            return self.var(scope)
        k = self.r.random()
        d = depth - 1
        if k < 0.12:
            return self.datum(depth)
        if k < 0.2:
            return self.var(scope)
        if k < 0.32:
            f = self.choice(NUM_FUNS + CMP_FUNS)
            n = self.r.randint(1, 4) if self.chance(0.1) else self.r.randint(2, 3)
            args = [self.num_expr(d, scope) for _ in range(n)]
            return f"({f} {' '.join(args)})"
        if k < 0.38:
            f = self.choice(STR_FUNS)
            n = self.r.randint(2, 3) if self.chance(0.9) else 1
            return f"({f} {' '.join(self.str_expr(d, scope) for _ in range(n))})"
        if k < 0.46:
            f = self.choice(["cons", "list", "car", "cdr"])
            if f == "cons":
                return f"(cons {self.expr(d, scope)} {self.expr(d, scope)})"
            if f == "list":
                return f"(list {' '.join(self.expr(d, scope) for _ in range(self.r.randint(0, 3)))})"
            return f"({f} {self.list_expr(d, scope)})"
        if k < 0.52:
            return f"({self.choice(PREDS)} {self.expr(d, scope)})"
        if k < 0.56:
            return f"({self.choice(['eqv?', 'equal?'])} {self.expr(d, scope)} {self.expr(d, scope)})"
        if k < 0.62:
            t = self.cond_expr(d, scope)
            if self.chance(0.75):
                return f"(if {t} {self.expr(d, scope)} {self.expr(d, scope)})"
            return f"(if {t} {self.expr(d, scope)})"
        if k < 0.67:
            clauses = []
            for _ in range(self.r.randint(1, 3)):
                body = " ".join(self.expr(d, scope) for _ in range(self.r.randint(1, 2)))
                clauses.append(f"({self.cond_expr(d, scope)} {body})")
            if self.chance(0.5):
                clauses.append(f"(else {self.expr(d, scope)})")
            return "(cond " + " ".join(clauses) + ")"
        if k < 0.71:
            f = self.choice(["and", "or"])
            return f"({f} {' '.join(self.cond_expr(d, scope) for _ in range(self.r.randint(2, 3)))})"
        if k < 0.74:
            return f"(not {self.cond_expr(d, scope)})"
        if k < 0.77:
            return f"(begin {' '.join(self.expr(d, scope) for _ in range(self.r.randint(1, 3)))})"
        if k < 0.82:
            names = self.r.sample(["x", "y", "z", "w"], self.r.randint(0, 2))
            binds = " ".join(f"({n} {self.expr(d, scope)})" for n in names)
            body = " ".join(self.expr(d, list(scope) + names) for _ in range(self.r.randint(1, 2)))
            return f"(let ({binds}) {body})"
        if k < 0.86 and self.funcs:
            f = self.choice(list(self.funcs))
            n = self.funcs[f]
            if self.chance(0.1):
                n += self.choice([-1, 1]) if n > 0 else 1
            return f"({f} {' '.join(self.expr(d, scope) for _ in range(n))})".replace(" )", ")")
        if k < 0.88:
            params = self.r.sample(["p", "q", "r"], self.r.randint(0, 2))
            body = self.expr(d, params)
            lam = f"(lambda ({' '.join(params)}) {body})"
            if self.chance(0.6):
                return f"({lam} {' '.join(self.expr(d, scope) for _ in params)})".replace(" )", ")")
            return lam
        if k < 0.9:
            return f"(set! {self.choice(self.globals + list(scope))} {self.expr(d, scope)})"
        if k < 0.93:
            f = self.choice(["write", "display-string", "newline"])
            if f == "newline":
                return "(newline)"
            if f == "display-string":
                return f"(display-string {self.str_expr(d, scope)})"
            return f"(write {self.expr(d, scope)})"
        if k < 0.95:
            f = self.choice(["symbol->string", "number->string", "create-error-object"])
            arg = {"symbol->string": lambda: self.choice(["'abc", "'x", "(car '(a b))", "1"]),
                   "number->string": lambda: self.num_expr(d, scope),
                   "create-error-object": lambda: self.str_expr(d, scope)}[f]()
            return f"({f} {arg})"
        if k < 0.97:
            return f"(eval '{self.expr(d, [])})"
        if self.no_value_funcs and self.chance(0.5):
            return f"({self.choice(self.no_value_funcs)} 1)"
        return self.error_expr(d, scope)

    def num_expr(self, d, scope):
        if self.chance(0.75):
            return self.num()
        if self.chance(0.08):
            return self.datum(1)
        return self.expr(d, scope) if self.chance(0.5) else self.var(scope)

    def str_expr(self, d, scope):
        if self.chance(0.75):
            return self.string_tok()
        if self.chance(0.3):
            return "(symbol->string 'sym)"
        return self.expr(d, scope)

    def list_expr(self, d, scope):
        if self.chance(0.7):
            return "'" + self.sexp(2)
        return self.expr(d, scope)

    def cond_expr(self, d, scope):
        k = self.r.random()
        if k < 0.5:
            f = self.choice(CMP_FUNS)
            return f"({f} {self.num_expr(d, scope)} {self.num_expr(d, scope)})"
        if k < 0.65:
            return self.choice(["#t", "nil", "#f", "1", "'()"])
        return self.expr(d, scope)

    def error_expr(self, d, scope):
        return self.choice([
            "(car 3)", "(cdr nil)", "(+ 1 \"a\")", "(/ 5 0)", "(/ 5.0 0)", "(cons 1)",
            "(car 1 2)", "(3 4)", "(\"x\" 1)", "(undefinedFn 1)", "(cons 1 . 2)",
            "((car (list car)) '(1 2))", "((lambda (x) x))", "(if)", "(and 1)", "(begin)",
            "(cond)", "(cond 1)", "(cond (1))", "(define)", "(lambda x)", "(let ((x)) x)",
            "(let ((1 2)) 3)", "(set! car 1)", "(define car 1)", "(lambda (car) 1)",
            "(string-append \"a\" 1)", "(symbol->string \"a\")", "(number->string 'a)",
            "(exit 1)", "(verbose)", "(quote)", "(quote 1 2)", "(begin (define zz 1))",
            "(begin (clean-environment))", "(if #f 1)", "(cond (#f 1))",
            "(cons (if #f 1) 2)", "(if (cond (#f 1)) 1 2)", "(and (if #f 1) 1)",
            "((if #f 1) 2)", "(let ((x (if #f 1))) x)", "(eval '(1 2))", "(eval (quote zzz))",
            "(display-string 5)", "(create-error-object 'x)", "(+ 'a 1)", "(> 1 \"2\")",
            "(string>? \"a\" 'b)", "(eqv? 1)", "(not 1 2)", "(list? 1 2)", "(write)",
            "(display-string (create-error-object \"oops\"))", "(car '())", "(nil 1)",
            "(#t 1)", "(1.5 2)", "('a 1)", "(eval '(define zq 5))", "(eval '(clean-environment))",
        ])

    def toplevel(self):
        k = self.r.random()
        if k < 0.15:
            name = self.choice(["a", "b", "c", "x1", "lst", "s", "fn"])
            if name not in self.globals:
                self.globals.append(name)
            return f"(define {name} {self.expr(2, [])})"
        if k < 0.3:
            name = self.choice(["f", "g", "h", "F2", "add", "my-fn"])
            params = self.r.sample(["x", "y", "z", "n", "lst"], self.r.randint(0, 3))
            body = " ".join(self.expr(self.r.randint(1, 3), params) for _ in range(self.r.randint(1, 2)))
            self.funcs[name] = len(params)
            return f"(define ({name} {' '.join(params)}) {body})".replace(" )", ")")
        if k < 0.33:
            return self.recursive_def()
        if k < 0.36:
            name = self.choice(["myCons", "first", "rest", "plus"])
            target = self.choice(["cons", "car", "cdr", "+", "list"])
            self.funcs[name] = {"cons": 2, "car": 1, "cdr": 1, "+": 2, "list": 1}[target]
            return f"(define {name} {target})"
        if k < 0.38:
            name = self.choice(["nv", "nv2"])
            self.funcs[name] = 1
            if name not in self.no_value_funcs:
                self.no_value_funcs.append(name)
            return f"(define ({name} x) (cond ((> x 5) x)))"
        if k < 0.4:
            return self.choice(["(clean-environment)", "(verbose nil)", "(verbose #t)", "(verbose?)",
                                "(verbose 'x)"])
        if k < 0.44:
            return self.read_form()
        if k < 0.49:
            return self.error_expr(1, [])
        if k < 0.505:
            return self.deep_form()
        if k < 0.52:
            return self.sexp(2)  # raw data used as code
        if k < 0.54:
            return self.choice([")", ".", "(1 . 2 3)", "'(1 \"open", "(a . b . c)"])
        return self.expr(self.r.randint(1, 4), [])

    def deep_form(self):
        n = self.r.randint(20, 150)
        k = self.r.random()
        if k < 0.25:
            return "'" + "(" * n + "x" + ")" * n
        if k < 0.5:
            return "(+ 1 " * n + "0" + ")" * n
        if k < 0.65:
            return "(car " * n + "'" + "(" * n + "deep" + ")" * n + ")" * n
        if k < 0.8 and "fact" in self.funcs:
            return f"(fact {self.r.randint(0, 40)})"
        if k < 0.9 and "cnt" in self.funcs:
            return f"(cnt {self.r.randint(0, 300)})"
        if "len" in self.funcs:
            return "(len '(" + " ".join(str(i) for i in range(n)) + "))"
        return "(list " + " ".join(str(i) for i in range(n)) + ")"

    def recursive_def(self):
        name = self.choice(["fact", "len", "sum", "cnt"])
        self.funcs[name] = 1
        body = {
            "fact": "(define (fact n) (if (<= n 0) 1 (* n (fact (- n 1)))))",
            "len": "(define (len l) (if (null? l) 0 (+ 1 (len (cdr l)))))",
            "sum": "(define (sum l) (cond ((null? l) 0) ((pair? l) (+ (car l) (sum (cdr l)))) (else 0)))",
            "cnt": "(define (cnt n) (cond ((> n 0) (cnt (- n 1))) (else 'done)))",
        }[name]
        return body

    def read_form(self):
        data = self.sexp(2) if self.chance(0.8) else self.broken()
        k = self.r.random()
        if k < 0.4:
            return f"(read) {data}"
        if k < 0.6:
            return f"(define rd (read))\n{data}\nrd"
        if k < 0.8:
            return f"(eval (read)) {self.expr(1, [])}"
        return f"(error-object? (read))\n{data}"

    def program(self):
        prelude = ["(define a " + self.choice(["5", "10", "-3", "2.5", '"str"', "'(1 2 3)", "'x"]) + ")",
                   "(define b " + self.choice(["3", "'(1 2 3)", "'(4 . 5)", "7", "'b"]) + ")"]
        forms = prelude + [self.toplevel() for _ in range(self.r.randint(10, 45))]
        text = ""
        for f in forms:
            text += f + self.choice(["\n", "\n", "\n", " ", "  ; c\n"])
        end = self.r.random()
        if end < 0.6:
            text += "(exit)\n"
            if self.chance(0.2):
                text += "(junk\n"
        elif end < 0.75:
            text += "(cons 1 "
        elif end < 0.85:
            text += "(define (unfinished x)\n"
        return "1\n" + text


# --------------------------------------------------------------------------- driver

def save_disagreement(name, inp, spec_out, other_out, other_label):
    os.makedirs(DIS_DIR, exist_ok=True)
    base = os.path.join(DIS_DIR, name)
    with open(base + ".in", "w", encoding="utf-8", newline="") as f:
        f.write(inp)
    with open(base + ".spec.out", "w", encoding="utf-8", newline="") as f:
        f.write(norm(spec_out) + "\n")
    with open(base + f".{other_label}.out", "w", encoding="utf-8", newline="") as f:
        f.write(norm(other_out) + "\n")
    d = difflib.unified_diff(norm(other_out).split("\n"), norm(spec_out).split("\n"),
                             other_label, "spec", lineterm="", n=3)
    with open(base + ".diff", "w", encoding="utf-8", newline="") as f:
        f.write("\n".join(d) + "\n")


def split_forms(text):
    """Split a generated input into chunks of lines (for shrinking)."""
    lines = text.split("\n")
    return lines[0], lines[1:]


def shrink(project, inp, budget=40):
    """Greedy line-removal shrinking while the disagreement persists."""
    head, lines = split_forms(inp)

    def disagrees(ls):
        t = head + "\n" + "\n".join(ls)
        so = run_spec(project, t)
        to, te = run_teacher_full(project, t)
        if "Exception" in te or te == "TIMEOUT":
            return False
        return norm(so) != norm(to)

    chunk = max(1, len(lines) // 2)
    while chunk >= 1 and budget > 0:
        i = 0
        changed = False
        while i < len(lines) and budget > 0:
            cand = lines[:i] + lines[i + chunk:]
            budget -= 1
            if cand and disagrees(cand):
                lines = cand
                changed = True
            else:
                i += chunk
        if not changed:
            chunk //= 2
    return head + "\n" + "\n".join(lines) + "\n"


def one_case(args):
    project, idx, inp = args
    # the spec is exercised with all project levels 2, 3, 4 (one teacher jar for all three)
    so = run_spec(project if project == 1 else 2 + idx % 3, inp)
    to, te = run_teacher_full(project, inp)
    crashed = ("Exception" in te) or te == "TIMEOUT"
    return project, idx, inp, so, to, te, crashed


PROBE_DIR = os.path.join(SPEC_DIR, "tests", "probes")


def run_probes(report):
    """Hand-written regression inputs (tests/probes/p<project>_*.txt) compared with the teacher."""
    names = sorted(f for f in os.listdir(PROBE_DIR) if f.endswith(".txt"))
    ok = 0
    for f in names:
        project = int(f[1])
        with open(os.path.join(PROBE_DIR, f), encoding="utf-8", newline="") as h:
            inp = h.read()
        so = run_spec(project, inp)
        to, te = run_teacher_full(project, inp)
        if norm(so) == norm(to):
            ok += 1
        else:
            save_disagreement("probe_" + f[:-4], inp, so, to, "teacher")
    report.append(f"probes: {ok}/{len(names)} hand-written probe inputs agree with the teacher")


DEV_DIR = os.path.join(SPEC_DIR, "tests", "deviations")


def run_deviations(report):
    """Inputs illustrating the documented teacher deviations (TEACHER_DEVIATIONS.md).
    They are expected to differ; the outputs are saved as deviation_* for inspection."""
    names = sorted(f for f in os.listdir(DEV_DIR) if f.endswith(".txt"))
    differ = 0
    for f in names:
        project = int(f[1])
        with open(os.path.join(DEV_DIR, f), encoding="utf-8", newline="") as h:
            inp = h.read()
        so = run_spec(project, inp)
        to, te = run_teacher_full(project, inp)
        if te.strip():
            to = to + "\n[teacher stderr] " + te.strip().split("\n")[0]
        if norm(so) != norm(to):
            differ += 1
        save_disagreement("deviation_" + f[:-4], inp, so, to, "teacher")
    report.append(f"documented deviations: {differ}/{len(names)} illustration inputs differ from the teacher (expected: all)")


JAVAFMT_DIR = os.path.join(HERE, "ourscheme_javafmt")


def run_float_check(report, n=20000, seed=9):
    """FLOAT reading + printing versus Java's own Double.parseDouble / String.format
    (the library named in OurSchemeProj1.md p.2), including the near-half banner rule."""
    r = random.Random(seed)
    lits = []
    for _ in range(n):
        k = r.random()
        if k < 0.4:
            s = f"{r.uniform(-1e4, 1e4):.{r.randint(1, 8)}f}"
        elif k < 0.6:
            e = r.randint(-25, 25)
            m = r.randint(1, 10 ** r.randint(1, 17))
            if e >= 0:
                s = str(m) + "0" * e + "." + str(r.randint(0, 99))
            else:
                s = str(m).rjust(-e + 1, "0")
                s = s[:len(s) + e] + "." + s[len(s) + e:]
        elif k < 0.8:
            s = f"{r.uniform(-1, 1) * 10 ** r.randint(-8, 20):.20f}"
        else:
            s = f"{r.randint(0, 99999)}.{r.randint(0, 999):03d}{r.choice(['4', '5', '6', '49', '51', '499', '501', ''])}"
        lits.append(s)
    text = "\n".join(lits) + "\n"
    so = run_spec(1, "1\n" + text)
    sp = [x.strip().replace("[[[[[============== ERROR-WARNING --------------- >>>>>>>", "W<")
          .replace("<<<<<< --------------- ERROR-WARNING ==============]]]]]", ">")
          for x in so.split("\n> ")[1:-1]]
    jo = subprocess.run(["java", "-cp", JAVAFMT_DIR, "JavaFmt"], input=text.encode(),
                        capture_output=True).stdout.decode().replace("\r", "").split("\n")
    ok = sum(1 for a, b in zip(sp, jo) if a == b)
    report.append(f"float printing: {ok}/{n} random FLOAT literals printed exactly as Java "
                  f"Double.parseDouble + String.format (+ banner rule)")


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--corpus-only", action="store_true",
                    help="only the fixed tests (judge corpus, probes, deviations, float check)")
    ap.add_argument("--n1", type=int, default=150, help="number of generated project-1 inputs")
    ap.add_argument("--n2", type=int, default=300, help="number of generated project-2..4 inputs")
    ap.add_argument("--seed", type=int, default=12345)
    ap.add_argument("--jobs", type=int, default=6)
    ap.add_argument("--no-shrink", action="store_true")
    ap.add_argument("--max-shrink", type=int, default=15)
    ap.add_argument("--report", default=os.path.join(SPEC_DIR, "last_diff_report.txt"))
    a = ap.parse_args()
    sys.stdout.reconfigure(encoding="utf-8")

    os.makedirs(DIS_DIR, exist_ok=True)
    for f in os.listdir(DIS_DIR):
        os.remove(os.path.join(DIS_DIR, f))

    report = []
    run_corpus(report)
    print(report[-1])
    run_probes(report)
    print(report[-1])
    run_deviations(report)
    print(report[-1])
    run_float_check(report)
    print(report[-1])
    if a.corpus_only:
        write_report(a.report, report)
        return

    rnd = random.Random(a.seed)
    cases = []
    for i in range(a.n1):
        cases.append((1, i, G(random.Random(rnd.random())).program1()))
    for i in range(a.n2):
        cases.append((2, i, G2(random.Random(rnd.random())).program()))
    # project-1 style inputs (random data, syntax errors) evaluated by the project 2-4 semantics
    for i in range(a.n1 // 3):
        cases.append((2, a.n2 + i, G(random.Random(rnd.random())).program1()))

    stats = {1: [0, 0, 0, 0, 0], 2: [0, 0, 0, 0, 0]}  # inputs, agree, crash, forms, agree-forms
    dis = []
    crash_kinds = {}
    crash_prefix_bad = []
    with cf.ThreadPoolExecutor(a.jobs) as ex:
        for project, idx, inp, so, to, te, crashed in ex.map(one_case, cases):
            st = stats[project]
            st[0] += 1
            # per-prompt agreement (each "> " block of the output)
            sb = norm(so).split("\n> ")
            tb = norm(to).split("\n> ")
            if crashed:
                st[2] += 1
                exc = next((l.strip() for l in te.split("\n") if "Exception" in l), te.strip()[:80])
                crash_kinds[exc] = crash_kinds.get(exc, 0) + 1
                # compare the prompts the teacher completed before it crashed
                done = tb[:-1]
                if [x for x in sb[:len(done)]] != done:
                    crash_prefix_bad.append((project, idx, inp, so, to))
                continue
            st[3] += max(len(sb), len(tb))
            st[4] += sum(1 for x, y in zip(sb, tb) if x == y)
            if norm(so) == norm(to):
                st[1] += 1
            else:
                dis.append((project, idx, inp, so, to))

    shrunk = 0
    for project, idx, inp, so, to in dis:
        name = f"gen_p{'1' if project == 1 else '2-4'}_{idx:04d}"
        if not a.no_shrink and shrunk < a.max_shrink:
            shrunk += 1
            small = shrink(project, inp)
            save_disagreement(name + "_min", small, run_spec(project, small),
                              run_teacher_full(project, small)[0], "teacher")
        save_disagreement(name, inp, so, to, "teacher")

    for p, label in ((1, "project 1 (OurSchemeProj1.jar)"), (2, "projects 2-4 (OurSchemeProj2_4.jar)")):
        n, ok, cr, forms, okf = stats[p]
        valid = n - cr
        line = (f"{label}: {ok}/{valid} generated inputs agree exactly"
                f" ({100.0 * ok / max(valid, 1):.1f}%); per-prompt agreement {okf}/{forms}"
                f" ({100.0 * okf / max(forms, 1):.2f}%); teacher crashed on {cr} input(s) (excluded)")
        report.append(line)
        print(line)
    for k, v in sorted(crash_kinds.items(), key=lambda kv: -kv[1]):
        report.append(f"  teacher crash x{v}: {k}")
    report.append(f"inputs on which the teacher crashed and the spec disagrees before the crash: {len(crash_prefix_bad)}")
    for project, idx, inp, so, to in crash_prefix_bad:
        save_disagreement(f"crashprefix_p{project}_{idx:04d}", inp, so, to, "teacher")
    report.append(f"disagreements saved: {len(dis)} (directory {DIS_DIR})")
    print(report[-1])
    write_report(a.report, report)


def write_report(path, report):
    with open(path, "w", encoding="utf-8") as f:
        f.write("\n".join(report) + "\n")


if __name__ == "__main__":
    main()
