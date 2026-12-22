"""Input generation (random differential inputs + small-scope exhaustive inputs) into the
campaign database (results\\campaign.db, table inputs).

Random inputs (method A) reuse the spec authors' generators with fixed seeds:
  OurScheme P1   : diff_ourscheme.G(Random(seed)).program1()
  OurScheme P2-4 : diff_ourscheme.G2 restricted to the features of the level (see LEVEL_FORBIDDEN),
                   85 %; the rest are program1() inputs filtered the same way
  OurC P1-4      : ourc_gen.generate(project, seed, size=25, with_deviations=(i odd))
  seed of input i of project p = SEED_BASE[lang] + 100000*p + i

Small-scope inputs (method B), see README.md for the exact bounds.
"""
import itertools
import random
import re

import diff_ourscheme as DS
import ourc_gen

SEED_BASE = {"OurScheme": 20270000, "OurC": 30270000}

# ------------------------------------------------------------------ OurScheme level features
P4_ONLY = {"create-error-object", "error-object?", "read", "write", "display-string", "newline",
           "symbol->string", "number->string", "eval", "set!"}
P3_ONLY = {"lambda", "let", "verbose", "verbose?"}
LEVEL_FORBIDDEN = {1: set(), 2: P3_ONLY | P4_ONLY, 3: set(P4_ONLY), 4: set()}
STR_RE = re.compile(r'"(?:\\.|[^"\\\n])*"?')
SYM_RE = re.compile(r"[^\s()'\"]+")
DEFUN_RE = re.compile(r"\(\s*define\s*\(")


def scheme_allowed(form, project):
    """True if the text uses only the features of the project level (P3 function definitions,
    lambda, let, verbose; P4 I/O, error objects, eval, set!)."""
    if project == 1:
        return True
    body = STR_RE.sub('"s"', form)
    syms = set(SYM_RE.findall(body))
    if syms & LEVEL_FORBIDDEN[project]:
        return False
    if project == 2 and DEFUN_RE.search(body):
        return False
    return True


class G2Level(DS.G2):
    def __init__(self, rnd, project):
        super().__init__(rnd)
        self.project = project

    def toplevel(self):
        for _ in range(40):
            f = super().toplevel()
            if scheme_allowed(f, self.project):
                return f
        return "(+ 1 2)"

    def program(self):
        t = super().program()
        if not scheme_allowed(t, self.project):
            # the tail fragment "(define (unfinished x)" of the original generator is P3 syntax
            t = t.replace("(define (unfinished x)\n", "(cons 1\n")
        return t


def scheme_random(project, i):
    seed = SEED_BASE["OurScheme"] + 100000 * project + i
    rnd = random.Random(seed)
    if project == 1:
        return seed, DS.G(rnd).program1()
    if rnd.random() < 0.85:
        return seed, G2Level(rnd, project).program()
    for _ in range(50):
        t = DS.G(rnd).program1()
        if scheme_allowed(t, project):
            return seed, t
    return seed, G2Level(rnd, project).program()


def ourc_random(project, i):
    seed = SEED_BASE["OurC"] + 100000 * project + i
    g, units = ourc_gen.generate(project, seed, 25, with_deviations=(i % 2 == 1))
    return seed, g.join(units)


def random_inputs(lang, project, n):
    for i in range(n):
        seed, text = (scheme_random if lang == "OurScheme" else ourc_random)(project, i)
        yield "R-%s-P%d-%05d" % (lang, project, i), "random seed=%d" % seed, text


# ------------------------------------------------------------------ small scope: OurScheme
SS_S1_ALPHA = ["(", ")", ".", "'", "1", "a", '"s"', "#t", "nil", "1.5"]
SS_S1_LEN = 4
SS_S2_ALPHA = ["(", ")", "'", ".", "1", "a", '"s"', "#t", "nil", "car", "cons", "+", "define", "if"]
SS_S2_LEN = 3
SS_S3_ATOMS = ["1", "2.5", '"s"', "x", "'x", "'(1 2)", "#t", "nil", "car", "0"]
SS_S3_PRELUDE = "(define x 3)"
SCHEME_OPS = {
    2: ["cons", "list", "quote", "define", "car", "cdr", "atom?", "pair?", "list?", "null?", "integer?",
        "real?", "number?", "string?", "boolean?", "symbol?", "+", "-", "*", "/", "not", "and", "or",
        ">", ">=", "<", "<=", "=", "string-append", "string>?", "string<?", "string=?", "eqv?",
        "equal?", "begin", "if", "cond", "clean-environment", "exit"],
}
SCHEME_OPS[3] = SCHEME_OPS[2] + ["lambda", "let", "verbose", "verbose?"]
SCHEME_OPS[4] = SCHEME_OPS[3] + sorted(P4_ONLY)


def seqs(alpha, maxlen):
    for n in range(1, maxlen + 1):
        for t in itertools.product(alpha, repeat=n):
            yield t


def scheme_small_scope(project):
    if project == 1:
        for k, t in enumerate(seqs(SS_S1_ALPHA, SS_S1_LEN)):
            yield "S1-P1-%05d" % k, "S1 tokens " + " ".join(t), "1\n" + " ".join(t) + "\n"
        return
    for k, t in enumerate(seqs(SS_S2_ALPHA, SS_S2_LEN)):
        yield "S2-P%d-%05d" % (project, k), "S2 tokens " + " ".join(t), "1\n" + " ".join(t) + "\n"
    k = 0
    for op in SCHEME_OPS[project]:
        for n in range(0, 3):
            for args in itertools.product(SS_S3_ATOMS, repeat=n):
                form = "(" + " ".join((op,) + args) + ")"
                yield ("S3-P%d-%05d" % (project, k), "S3 form " + form,
                       "1\n" + SS_S3_PRELUDE + "\n" + form + "\n")
                k += 1


# ------------------------------------------------------------------ small scope: OurC
SS_C1_ALPHA = ["a", "5", "2.5", ":=", "+", "-", "*", "/", "(", ")", ";", "=", "<>", ">"]
SS_C1_LEN = 3
SS_C1_ALPHA4 = ["a", "5", ":=", "+", "/", "(", ")", ";"]
SS_C1_PRELUDE = "a := 2 ;"
SS_C2_ALPHA = ["x", "1", "int", "=", "+", "(", ")", ";", "{", "}", "cout", "<<", "if", "while", "[", "]"]
SS_C2_LEN = 3
SS_C2_PRELUDE = "int x ;\nx = 1 ;"
SS_C3_PRELUDE = "int x ;\nfloat y ;\nbool b ;\nstring s ;\nchar c ;\nx = 7 ;\ny = 2.5 ;\nb = true ;\ns = \"ab\" ;\nc = 'q' ;"
SS_C3_OPERANDS = ["x", "y", "2", "1.5", "'c'", '"s"', "true", "b", "s", "c"]
SS_C3_BINOPS = ["+", "-", "*", "/", "%", "<<", ">>", "<", ">", "<=", ">=", "==", "!=", "&", "|", "^",
                "&&", "||", ","]
SS_C3_UNARY = ["-x", "+x", "!b", "++x", "x++", "--x", "x--", "-y", "++y", "y--", "!true", "-2", "(x)",
               "x = 3", "x += 2", "x -= 2", "x *= 2", "x /= 2", "x %= 2", "y += 1.5", "s += \"t\"",
               "s = s + x", "b ? x : y", "x > 3 ? 1 : 2", "c + 1", "s + c", "s + y", "s + b"]


def ourc_small_scope(project):
    if project == 1:
        k = 0
        for t in itertools.chain(seqs(SS_C1_ALPHA, SS_C1_LEN),
                                 itertools.product(SS_C1_ALPHA4, repeat=4)):
            yield ("C1-P1-%05d" % k, "C1 tokens " + " ".join(t),
                   "1\n" + SS_C1_PRELUDE + "\n" + " ".join(t) + "\nquit\n")
            k += 1
        return
    for k, t in enumerate(seqs(SS_C2_ALPHA, SS_C2_LEN)):
        yield ("C2-P%d-%05d" % (project, k), "C2 tokens " + " ".join(t),
               "1\n" + SS_C2_PRELUDE + "\n" + " ".join(t) + "\nDone();\n")
    k = 0
    exprs = ["%s %s %s" % (a, op, b) for op in SS_C3_BINOPS for a in SS_C3_OPERANDS for b in SS_C3_OPERANDS]
    exprs += SS_C3_UNARY
    for e in exprs:
        st = "cout << ( %s ) ;" % e
        yield ("C3-P%d-%05d" % (project, k), "C3 stmt " + st,
               "1\n" + SS_C3_PRELUDE + "\n" + st + "\nDone();\n")
        k += 1


def small_scope(lang, project):
    return (scheme_small_scope if lang == "OurScheme" else ourc_small_scope)(project)
