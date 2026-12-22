"""Grammar-based random generators of OurC inputs (Projects 1-4).

Each generator returns a list of *units* (user inputs / commands, already rendered as text);
the program text is the units joined by newlines, preceded by the test-number line.
The generators follow:
  * OurC-Proj1-2016-07-16.md p.1 (Project 1 command grammar),
  * Our-C-Grammar-2016-07-15.md (Projects 2-4 grammar, all operators and precedences),
  * OurC-Proj3 p.1 type-compatibility rules (P3/P4 programs are generated well-typed so that
    their behaviour is fully specified),
and inject lexical / syntactic / semantic errors.

Constructs that the documents leave unspecified (division by zero, reading uninitialized
variables, out-of-range indices, cin input, ...) are avoided for P3/P4, as are the known teacher
defects listed in spec/OurC/TEACHER_DEVIATIONS.md (unless `with_deviations=True`).
"""
import random

# ----------------------------------------------------------------------------- rendering

PUNCT = set("()[]{};,")


def can_glue(a, b):
    """Two adjacent tokens may be written without white space if neither can merge."""
    if not a or not b:
        return False
    if a[-1] in PUNCT or b[0] in PUNCT:
        if a.endswith("/") and b.startswith("/"):
            return False
        return True
    return False


WORDS = ["note", "hello", "x+y", "TODO", "ok;", "a := b", "cout << x", "if ( x )", "end", "123", "$ @ #"]


def render(tokens, rng, newline_rate=0.05, comment_rate=0.02, glue_rate=0.3, no_nl_before_paren=False, protect=()):
    out = []
    for i, t in enumerate(tokens):
        if i > 0:
            a = tokens[i - 1]
            sep = " "
            r = rng.random()
            nl_ok = not (no_nl_before_paren and t == "(" and (a[:1].isalpha() or a[:1] == "_")) and i not in protect
            if r < newline_rate and nl_ok:
                sep = "\n" + " " * rng.randint(0, 6)
            elif r < newline_rate + comment_rate and nl_ok:
                sep = "  // " + rng.choice(WORDS) + "\n" + " " * rng.randint(0, 4)
            elif r < newline_rate + comment_rate + glue_rate and can_glue(a, t):
                sep = ""
            elif rng.random() < 0.1:
                sep = " " * rng.randint(2, 4)
            out.append(sep)
        out.append(t)
    return "".join(out)


# ----------------------------------------------------------------------------- Project 1

class P1Gen:
    """Project 1 commands (OurC-Proj1 p.1): assignments, arithmetic and boolean expressions,
    line comments, quit, and the three error classes."""

    def __init__(self, rng, with_deviations=False):
        self.rng = rng
        self.defined = []
        self.with_dev = with_deviations

    def num(self, nonzero=False):
        r = self.rng
        c = r.random()
        if c < 0.7:
            v = r.randint(1 if nonzero else 0, 60)
            return str(v) if r.random() > 0.1 else "00" + str(v)
        if c < 0.85:
            return r.choice(["1.5", "2.5", "0.5", "3.5", "12.2", "100.0", "7.0", "0.2"])
        return r.choice([".5", "3.", ".25", "10.", "1.0"])

    def factor(self, d, nonzero=False):
        r = self.rng
        c = r.random()
        if nonzero:
            n = self.num(True)
            while n in ("0", "000", "0.0"):
                n = self.num(True)
            return ["(", n, ")"] if c < 0.2 else [n]
        if c < 0.3 and self.defined:
            return [r.choice(self.defined)]
        if c < 0.75 or d <= 0:
            n = self.num()
            if r.random() < 0.25:
                return [r.choice(["+", "-"]), n]
            return [n]
        return ["("] + self.arith(d - 1) + [")"]

    def term(self, d):
        t = self.factor(d)
        for _ in range(self.rng.choice([0, 0, 1, 1, 2])):
            op = self.rng.choice(["*", "/"])
            t += [op] + self.factor(d, nonzero=(op == "/"))
        return t

    def arith(self, d=2):
        t = self.term(d)
        for _ in range(self.rng.choice([0, 1, 1, 2, 3])):
            t += [self.rng.choice(["+", "-"])] + self.term(d)
        return t

    def name(self):
        r = self.rng
        if self.defined and r.random() < 0.5:
            return r.choice(self.defined)
        return r.choice(["a", "b", "abc", "x1", "salary", "monthsPerYear", "this_is_a_name", "Total", "v_2"])

    def command(self):
        r = self.rng
        c = r.random()
        if c < 0.3:
            x = self.name()
            toks = [x, ":="] + self.arith()
            if x not in self.defined:
                self.defined.append(x)
            return toks + [";"]
        if c < 0.55:
            toks = self.arith()
            if not self.with_dev and len(toks) == 1 and toks[0][0].isalpha():
                toks += ["+", "0"]          # avoid the teacher's 'ID ;' defect
            return toks + [";"]
        if c < 0.75:
            return self.arith() + [r.choice(["=", "<>", ">", "<", ">=", "<="])] + self.arith() + [";"]
        return self.error_command()

    def error_command(self):
        r = self.rng
        toks = self.arith() + [";"]
        kind = r.random()
        pos = r.randint(0, len(toks) - 1)
        if pos == 1 and toks[0][:1].isalpha() and not self.with_dev:
            pos = 0                 # never create the command 'ID ;' (TEACHER_DEVIATIONS D-P1-ID-SEMI)
        if kind < 0.35:      # lexical
            bad = r.choice(["$", "@", "#", "_x", ":", "'", '"', "!", "&", ". ", "?", "%", "{"])
            toks.insert(pos, bad)
        elif kind < 0.7:     # syntactic
            bad = r.choice([")", "(", "*", "/", ";", "+", "12", "a", ":=", "=", "quit", "3.4.5"])
            toks.insert(pos, bad)
        else:                # semantic
            toks.insert(pos, r.choice(["+", "-", "*"]))
            toks.insert(pos + 1, r.choice(["undef1", "zz", "quit", "Undefined"]))
            if pos == 0:
                toks = ["0"] + toks
        return toks

    def program(self, n=25):
        units = []
        for _ in range(n):
            toks = self.command()
            protect = ()
            if not self.with_dev and len(toks) >= 2 and toks[-1] == ";" and toks[-2][:1].isalpha():
                # a line break before a final 'ID ;' could leave the command 'ID ;' after an
                # error-skipped line: avoid the teacher's 'ID ;' defect (TEACHER_DEVIATIONS D-P1-ID-SEMI)
                protect = (len(toks) - 2, len(toks) - 1)
            units.append(render(toks, self.rng, newline_rate=0.06, comment_rate=0.04, protect=protect))
        tail = self.rng.choice(["quit", "quit\n1+2;", "quit // bye", "  quit$#@"])
        units.append(tail)
        return units

    def join(self, units):
        r = self.rng
        out = []
        for i, u in enumerate(units):
            out.append(u)
            if i < len(units) - 1:
                out.append(r.choice(["\n", "\n", "\n", " ", "\n\n", "  // c\n"]))
        return "1\n" + "".join(out) + "\n"


# ----------------------------------------------------------------------------- expression trees

LEVEL = {"||": 2, "&&": 3, "|": 4, "^": 5, "&": 6, "==": 7, "!=": 7, "<": 8, ">": 8, "<=": 8, ">=": 8,
         "<<": 9, ">>": 9, "+": 10, "-": 10, "*": 11, "/": 11, "%": 11}
UNARY = 12
ATOM = 13


def level(n):
    k = n[0]
    if k == "bin":
        return LEVEL[n[1]]
    if k in ("asg", "cond"):
        return 1
    if k == "comma":
        return 0
    if k in ("un", "pre"):
        return UNARY
    if k == "post":
        return UNARY + 0.5
    return ATOM


def toks(n):
    """Token list of an expression tree with the parentheses required by Grammar p.3-5."""
    k = n[0]
    if k == "const":
        return [n[1]]
    if k == "var":
        return [n[1]]
    if k == "idx":
        return [n[1], "["] + toks(n[2]) + ["]"]
    if k == "call":
        out = [n[1], "("]
        for i, a in enumerate(n[2]):
            if i:
                out.append(",")
            out += wrap(a, 1)
        return out + [")"]
    if k == "paren":
        return ["("] + toks(n[1]) + [")"]
    if k == "un":
        c = n[2]
        if c[0] in ("const", "var", "idx", "call", "paren", "un"):
            return [n[1]] + toks(c)
        return [n[1], "("] + toks(c) + [")"]
    if k == "pre":
        return [n[1]] + toks(n[2])
    if k == "post":
        return toks(n[2]) + [n[1]]
    if k == "bin":
        L = LEVEL[n[1]]
        lt = toks(n[2]) if level(n[2]) >= L else ["("] + toks(n[2]) + [")"]
        rt = toks(n[3]) if level(n[3]) > L else ["("] + toks(n[3]) + [")"]
        return lt + [n[1]] + rt
    if k == "asg":
        return toks(n[2]) + [n[1]] + wrap(n[3], 1)
    if k == "cond":
        return wrap(n[1], 2) + ["?"] + wrap(n[2], 1) + [":"] + wrap(n[3], 1)
    if k == "comma":
        out = []
        for i, a in enumerate(n[1]):
            if i:
                out.append(",")
            out += wrap(a, 1)
        return out
    raise ValueError(k)


def wrap(n, minlevel):
    return toks(n) if level(n) >= minlevel else ["("] + toks(n) + [")"]


# ----------------------------------------------------------------------------- Projects 2-4

TYPES = ["int", "float", "char", "bool", "string"]
NICE_FLOATS = ["1.5", "0.5", "2.5", "10.5", "3.0", ".5", "7.", "100.5", "0.2", "1.25"]
STRINGS = ['"hi"', '"a b"', '"x\\n"', '"Value : "', '" "', '"\\n"', '"OK"', '"--"']
CHARS = ["'a'", "'z'", "'Q'", "' '", "'7'", "'#'"]


class Scope:
    def __init__(self, parent=None):
        self.vars = {}      # name -> (type, size or None)
        self.parent = parent

    def lookup(self, n):
        s = self
        while s:
            if n in s.vars:
                return s.vars[n]
            s = s.parent
        return None

    def all(self):
        d = {}
        chain = []
        s = self
        while s:
            chain.append(s)
            s = s.parent
        for s in reversed(chain):
            d.update(s.vars)
        return d


class LangGen:
    """OurC programs for Projects 2-4."""

    def __init__(self, rng, project, with_deviations=False):
        self.rng = rng
        self.p = project
        self.with_dev = with_deviations
        self.globals = Scope()
        self.funcs = {}          # name -> (ret, params) ; params: list of (type, byref, name, size)
        self.counter_id = 0
        self.in_func = None      # (ret type) when generating a function body
        self.loop_counters = {}  # counter name -> bound (valid index range [0, bound))
        self.typed = project >= 3
        self.calls = {}          # function name -> names it calls
        self.cur_calls = set()

    # ---------------------------------------------------------------- helpers
    def r(self):
        return self.rng.random()

    def fresh(self, prefix):
        self.counter_id += 1
        return "%s%d" % (prefix, self.counter_id)

    def vars_of(self, scope, ty, array=False):
        out = []
        for n, (t, size) in scope.all().items():
            if (size is not None) == array and (ty is None or t == ty) and n not in self.loop_counters:
                out.append((n, size))
        return out

    # ---------------------------------------------------------------- untyped (P2)
    def u_expr(self, scope, d):
        """Any grammatical expression over declared names (Project 2: no evaluation)."""
        r = self.r()
        names = list(scope.all().items())
        if d <= 0 or r < 0.25:
            return self.u_atom(scope)
        if r < 0.55:
            op = self.rng.choice(list(LEVEL))
            return ("bin", op, self.u_expr(scope, d - 1), self.u_expr(scope, d - 1))
        if r < 0.62:
            return ("un", self.rng.choice(["+", "-", "!"]), self.u_expr(scope, d - 1))
        if r < 0.68 and names:
            lv = self.u_lvalue(scope, d)
            return ("asg", self.rng.choice(["=", "+=", "-=", "*=", "/=", "%="]), lv, self.u_expr(scope, d - 1))
        if r < 0.74 and names:
            lv = self.u_lvalue(scope, d)
            return (self.rng.choice(["pre", "post"]), self.rng.choice(["++", "--"]), lv)
        if r < 0.80:
            return ("cond", self.u_expr(scope, d - 1), self.u_expr(scope, d - 1), self.u_expr(scope, d - 1))
        if r < 0.85:
            return ("paren", ("comma", [self.u_expr(scope, d - 1) for _ in range(self.rng.randint(2, 3))]))
        if r < 0.92 and self.funcs:
            f = self.rng.choice(list(self.funcs))
            return ("call", f, [self.u_expr(scope, d - 1) for _ in range(self.rng.randint(0, 3))])
        return ("paren", self.u_expr(scope, d - 1))

    def u_lvalue(self, scope, d):
        names = list(scope.all().items())
        n, (t, size) = self.rng.choice(names)
        if size is not None or self.r() < 0.2:
            return ("idx", n, self.u_expr(scope, d - 1))
        return ("var", n)

    def u_atom(self, scope):
        r = self.r()
        names = list(scope.all().items())
        if r < 0.45 and names:
            n, (t, size) = self.rng.choice(names)
            if size is not None:
                return ("idx", n, ("const", str(self.rng.randint(0, size - 1))))
            return ("var", n)
        c = self.r()
        if c < 0.4:
            return ("const", str(self.rng.randint(0, 99)))
        if c < 0.55:
            return ("const", self.rng.choice(NICE_FLOATS + ["0023", "35.67", ".35", "35."]))
        if c < 0.7:
            return ("const", self.rng.choice(STRINGS))
        if c < 0.85:
            return ("const", self.rng.choice(CHARS))
        return ("const", self.rng.choice(["true", "false"]))

    # ---------------------------------------------------------------- typed (P3/P4)
    def t_atom(self, scope, ty):
        r = self.r()
        cands = self.vars_of(scope, ty)
        arrs = self.vars_of(scope, ty, array=True)
        if r < 0.35 and cands:
            return ("var", self.rng.choice(cands)[0])
        if r < 0.55 and arrs:
            n, size = self.rng.choice(arrs)
            return ("idx", n, self.t_index(scope, size))
        if ty == "int":
            v = self.rng.randint(0, 40)
            return ("const", str(v))
        if ty == "float":
            return ("const", self.rng.choice(NICE_FLOATS))
        if ty == "bool":
            return ("const", self.rng.choice(["true", "false"]))
        if ty == "string":
            return ("const", self.rng.choice(STRINGS))
        return ("const", self.rng.choice(CHARS))

    def t_index(self, scope, size):
        ok = [c for c, b in self.loop_counters.items() if b <= size and scope.lookup(c)]
        if ok and self.r() < 0.5:
            return ("var", self.rng.choice(ok))
        if self.r() < 0.2:
            return ("bin", "-", ("const", str(min(size - 1, 3) + 1)), ("const", "1"))
        return ("const", str(self.rng.randint(0, size - 1)))

    def t_lvalue(self, scope, ty, array_ok=True):
        cands = self.vars_of(scope, ty)
        arrs = self.vars_of(scope, ty, array=True) if array_ok else []
        opts = [("var", n) for n, _ in cands] + [("idx", n, None, s) for n, s in arrs]
        if not opts:
            return None
        o = self.rng.choice(opts)
        if o[0] == "var":
            return o
        return ("idx", o[1], self.t_index(scope, o[3]))

    def calls_returning(self, ty):
        return [f for f, (rt, ps) in self.funcs.items() if rt == ty and f != self.cur_func_name()]

    def cur_func_name(self):
        return self.in_func[1] if self.in_func else None

    def t_call(self, scope, f, d):
        self.cur_calls.add(f)
        rt, ps = self.funcs[f]
        args = []
        for (pt, byref, pn, size) in ps:
            if size is not None:
                arrs = [n for n, s in self.vars_of(scope, pt, array=True) if s == size]
                args.append(("var", self.rng.choice(arrs)))
            elif byref:
                args.append(self.t_lvalue(scope, pt))
            else:
                a = self.t_expr(scope, pt, d - 1)
                if not self.with_dev and a[0] not in ("const", "var", "idx", "call") and toks(a)[0][:1] in tuple("(_abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ"):
                    # TEACHER_DEVIATIONS D-P4-ARG-EXPR: start such arguments with a constant
                    if pt in ("int", "float"):
                        a = ("bin", "+", ("const", "0"), a)
                    elif pt == "string":
                        a = ("bin", "+", ("const", '""'), a)
                    elif pt == "bool":
                        a = ("bin", "&&", ("const", "true"), a)
                    else:
                        a = self.t_atom(scope, pt)
                args.append(a)
        return ("call", f, args)

    def callable(self, scope, f):
        rt, ps = self.funcs[f]
        for (pt, byref, pn, size) in ps:
            if size is not None:
                if not [n for n, s in self.vars_of(scope, pt, array=True) if s == size]:
                    return False
            elif byref and self.t_lvalue(scope, pt) is None:
                return False
        return True

    def t_expr(self, scope, ty, d):
        """A well-typed expression of type `ty` (Proj3 p.1 compatibility rules)."""
        rng = self.rng
        r = self.r()
        if d <= 0 or r < 0.2:
            return self.t_atom(scope, ty)
        if self.p >= 4 and r < 0.3:
            fs = [f for f in self.calls_returning(ty) if self.callable(scope, f)]
            if fs:
                return self.t_call(scope, rng.choice(fs), d)
        if ty == "int":
            c = self.r()
            if c < 0.35:
                return ("bin", rng.choice(["+", "-", "*"]), self.t_expr(scope, "int", d - 1), self.t_expr(scope, "int", d - 1))
            if c < 0.45:
                return ("bin", rng.choice(["/", "%"]), self.t_expr(scope, "int", d - 1), ("const", str(rng.randint(1, 9))))
            if c < 0.5:
                return ("bin", rng.choice(["<<", ">>"]), self.t_expr(scope, "int", d - 1), ("const", str(rng.randint(1, 3))))
            if c < 0.58:
                return ("un", rng.choice(["-", "+"]), self.t_atom(scope, "int") if self.r() < 0.6 else ("paren", self.t_expr(scope, "int", d - 1)))
            if c < 0.68:
                lv = self.t_lvalue(scope, "int")
                if lv:
                    return (rng.choice(["pre", "post"]), rng.choice(["++", "--"]), lv)
            if c < 0.76:
                lv = self.t_lvalue(scope, "int")
                if lv:
                    op = rng.choice(["=", "+=", "-=", "*="])
                    return ("asg", op, lv, self.t_expr(scope, rng.choice(["int", "int", "float"]) if op == "=" else "int", d - 1))
            if c < 0.84:
                return ("cond", self.t_expr(scope, "bool", d - 1), self.t_expr(scope, "int", d - 1), self.t_expr(scope, "int", d - 1))
            if c < 0.88:
                return ("paren", ("comma", [self.t_expr(scope, rng.choice(TYPES), d - 1), self.t_expr(scope, "int", d - 1)]))
            return ("paren", self.t_expr(scope, "int", d - 1))
        if ty == "float":
            c = self.r()
            if c < 0.4:
                a, b = rng.choice([("float", "float"), ("int", "float"), ("float", "int")])
                return ("bin", rng.choice(["+", "-", "*"]), self.t_expr(scope, a, d - 1), self.t_expr(scope, b, d - 1))
            if c < 0.5:
                return ("bin", "/", self.t_expr(scope, rng.choice(["float", "int"]), d - 1), ("const", rng.choice(["2", "5", "0.5", "3", "2.0", "4"])))
            if c < 0.58:
                return ("un", "-", self.t_atom(scope, "float"))
            if c < 0.66:
                lv = self.t_lvalue(scope, "float")
                if lv:
                    return ("asg", rng.choice(["=", "+=", "-="]), lv, self.t_expr(scope, rng.choice(["float", "int"]), d - 1))
            if c < 0.72:
                lv = self.t_lvalue(scope, "float")
                if lv:
                    return (rng.choice(["pre", "post"]), rng.choice(["++", "--"]), lv)
            if c < 0.8:
                return ("cond", self.t_expr(scope, "bool", d - 1), self.t_expr(scope, "float", d - 1), self.t_expr(scope, "float", d - 1))
            return ("paren", self.t_expr(scope, "float", d - 1))
        if ty == "bool":
            c = self.r()
            if c < 0.45:
                a, b = rng.choice([("int", "int"), ("int", "int"), ("float", "int"), ("int", "float"), ("float", "float")])
                ops = ["<", ">", "<=", ">=", "==", "!="]
                return ("bin", rng.choice(ops), self.t_expr(scope, a, d - 1), self.t_expr(scope, b, d - 1))
            if c < 0.65:
                return ("bin", rng.choice(["&&", "||"]), self.t_expr(scope, "bool", d - 1), self.t_expr(scope, "bool", d - 1))
            if c < 0.75:
                return ("un", "!", self.t_atom(scope, "bool") if self.r() < 0.5 else ("paren", self.t_expr(scope, "bool", d - 1)))
            if c < 0.82:
                lv = self.t_lvalue(scope, "bool")
                if lv:
                    return ("asg", "=", lv, self.t_expr(scope, "bool", d - 1))
            if c < 0.88:
                return ("cond", self.t_expr(scope, "bool", d - 1), self.t_expr(scope, "bool", d - 1), self.t_expr(scope, "bool", d - 1))
            return ("paren", self.t_expr(scope, "bool", d - 1))
        if ty == "string":
            c = self.r()
            if c < 0.5:
                other = rng.choice(TYPES + ["string", "string"])
                if self.r() < 0.5:
                    return ("bin", "+", self.t_expr(scope, "string", d - 1), self.t_expr(scope, other, d - 1))
                return ("bin", "+", self.t_expr(scope, other, d - 1), self.t_expr(scope, "string", d - 1))
            if c < 0.62:
                lv = self.t_lvalue(scope, "string")
                if lv:
                    # right-hand sides of string assignments are built from constants only, so that
                    # strings cannot grow exponentially inside loops (s += s)
                    if self.r() < 0.5:
                        return ("asg", "=", lv, self.t_expr(Scope(), rng.choice(["string", "char"]), d - 1))
                    return ("asg", "+=", lv, self.t_expr(Scope(), rng.choice(TYPES), d - 1))
            if c < 0.7:
                return ("cond", self.t_expr(scope, "bool", d - 1), self.t_expr(scope, "string", d - 1), self.t_expr(scope, "string", d - 1))
            return ("paren", self.t_expr(scope, "string", d - 1))
        # char
        c = self.r()
        if c < 0.3:
            lv = self.t_lvalue(scope, "char")
            if lv:
                return ("asg", "=", lv, self.t_expr(scope, "char", d - 1))
        if c < 0.45:
            return ("cond", self.t_expr(scope, "bool", d - 1), self.t_expr(scope, "char", d - 1), self.t_expr(scope, "char", d - 1))
        return self.t_atom(scope, "char")

    # ---------------------------------------------------------------- statements
    def declare(self, scope, local=True):
        """`type_specifier Identifier rest_of_declarators` + initialization statements."""
        rng = self.rng
        ty = rng.choice(TYPES)
        names = []
        n = rng.choice([1, 1, 2, 3])
        pool = ["x", "y", "z", "a1", "a2", "s1", "f1", "b1", "c1", "tmp", "val", "arr", "_u", "Sum", "cnt"]
        for _ in range(n):
            nm = rng.choice(pool) if self.r() < 0.6 else self.fresh("v")
            if nm in [x for x, _ in names] or nm in self.loop_counters:
                continue
            size = rng.choice([None, None, None, 5, 6, 8, 10]) if self.r() < 0.5 else None
            if self.typed and not local and nm in self.globals.vars and self.globals.vars[nm] != (ty, size):
                nm = self.fresh("g")   # keep the types of existing globals stable (functions use them)
            names.append((nm, size))
        dtoks = [ty]
        for i, (nm, size) in enumerate(names):
            if i:
                dtoks.append(",")
            dtoks.append(nm)
            if size is not None:
                dtoks += ["[", str(size), "]"]
        dtoks.append(";")
        for nm, size in names:
            scope.vars[nm] = (ty, size)
        inits = []
        if self.typed:
            for nm, size in names:
                if size is None:
                    inits.append(["%s" % nm, "="] + toks(self.init_value(scope, ty)) + [";"])
                else:
                    for i in range(size):
                        inits.append([nm, "[", str(i), "]", "="] + toks(self.init_value(scope, ty)) + [";"])
        return dtoks, inits

    def init_value(self, scope, ty):
        # constants only: the names being declared are not initialized yet
        return self.t_atom(Scope(), ty)

    def new_counter(self, scope, bound):
        c = self.fresh("k")
        return c

    def stmt(self, scope, d, top=False):
        """`statement` (Grammar p.3) — typed for P3/P4, free for P2."""
        rng = self.rng
        r = self.r()
        if d <= 0 or r < 0.4:
            return self.simple_stmt(scope)
        if r < 0.55:
            c = self.cond_expr(scope)
            t = self.stmt(scope, d - 1)
            out = ["if", "("] + toks(c) + [")"] + t
            if self.r() < 0.5:
                out += ["else"] + self.stmt(scope, d - 1)
            return out
        if r < 0.75:
            return self.loop_stmt(scope, d)
        return self.compound(scope, d - 1)

    def cond_expr(self, scope):
        if self.typed:
            return self.t_expr(scope, "bool", 2)
        return self.u_expr(scope, 2)

    def compound(self, scope, d):
        inner = Scope(scope)
        out = ["{"]
        for _ in range(self.rng.randint(0, 3)):
            if self.r() < 0.35:
                dt, inits = self.declare(inner)
                out += dt
                for i in inits:
                    out += i
            else:
                out += self.stmt(inner, d)
        return out + ["}"]

    def loop_stmt(self, scope, d):
        """Bounded loops: `k = 0 ; while ( k < B ) { ... k++ ; }` (counter `k` is declared locally)."""
        rng = self.rng
        if not self.typed:
            c = self.u_expr(scope, 2)
            body = self.stmt(scope, d - 1)
            if self.r() < 0.6:
                return ["while", "("] + toks(c) + [")"] + body
            return ["do"] + body + ["while", "("] + toks(c) + [")", ";"]
        k = self.fresh("k")
        bound = rng.randint(1, 5)
        inner = Scope(scope)
        inner.vars[k] = ("int", None)
        self.loop_counters[k] = bound
        body = ["{"]
        for _ in range(rng.randint(1, 3)):
            body += self.stmt(inner, d - 1)
        body += [k, "++", ";", "}"]
        del self.loop_counters[k]
        head = ["{", "int", k, ";", k, "=", "0", ";"]
        if self.r() < 0.6 or (self.p == 3 and not self.with_dev):
            # (no do-while in P3: TEACHER_DEVIATIONS D-P3-DOWHILE)
            loop = ["while", "(", k, "<", str(bound), ")"] + body
        else:
            loop = ["do"] + body + ["while", "(", k, "<", str(bound), ")", ";"]
        return head + loop + ["}"]

    def simple_stmt(self, scope):
        rng = self.rng
        r = self.r()
        if not self.typed:
            if r < 0.08:
                return [";"]
            if r < 0.18:
                return ["cout", "<<"] + wrap(self.u_expr(scope, 1), 10) + ["<<", rng.choice(STRINGS), ";"]
            if r < 0.24 and scope.all():
                return ["cin", ">>"] + toks(self.u_lvalue(scope, 1)) + [";"]
            if r < 0.28:
                return ["return"] + (toks(self.u_expr(scope, 1)) if self.r() < 0.5 else []) + [";"]
            e = self.u_expr(scope, 3)
            return toks(e) + [";"]
        if r < 0.05:
            return [";"]
        if self.p >= 4 and r < 0.15:
            fs = [f for f in self.funcs if f != self.cur_func_name() and self.callable(scope, f)]
            if fs:
                return toks(self.t_call(scope, rng.choice(fs), 2)) + [";"]
        if r < 0.35:
            items = []
            for _ in range(rng.randint(1, 4)):
                items.append(self.t_expr(scope, rng.choice(TYPES), 2))
            out = ["cout"]
            for it in items:
                out += ["<<"] + wrap(it, 10)
            if self.r() < 0.6:
                out += ["<<", '"\\n"']
            return out + [";"]
        ty = rng.choice(TYPES)
        lv = self.t_lvalue(scope, ty)
        if lv is None or r < 0.45:
            e = self.t_expr(scope, rng.choice(TYPES), 3)
            return toks(e) + [";"]
        if ty in ("int", "float") and r < 0.55:
            return toks((rng.choice(["pre", "post"]), rng.choice(["++", "--"]), lv)) + [";"]
        if ty == "string":
            op = rng.choice(["=", "+="])
            return toks(lv) + [op] + wrap(self.t_expr(Scope(), rng.choice(TYPES) if op == "+=" else "string", 2), 1) + [";"]
        if ty in ("int", "float") and r < 0.7:
            op = rng.choice(["+=", "-=", "*="] + (["/=", "%="] if ty == "int" else ["/="]))
            if op in ("/=", "%="):
                return toks(lv) + [op, str(rng.randint(1, 7))] + [";"]
            return toks(lv) + [op] + wrap(self.t_expr(scope, rng.choice(["int", ty]), 2), 1) + [";"]
        src_ty = ty
        if ty == "int" and self.r() < 0.2:
            src_ty = "float"
        if ty == "float" and self.r() < 0.3:
            src_ty = "int"
        if ty == "string" and self.r() < 0.2:
            src_ty = "char"
        return toks(lv) + ["="] + wrap(self.t_expr(scope, src_ty, 3), 1) + [";"]

    # ---------------------------------------------------------------- functions (P2, P4)
    def function(self):
        rng = self.rng
        ret = rng.choice(["void"] + TYPES)
        name = rng.choice(["F", "G", "AddTwo", "Calc", "Show", "H1"]) if self.r() < 0.3 else self.fresh("Fn")
        if self.typed and any(name in c for c in self.calls.values()):
            name = self.fresh("Fn")   # redefining a callee could create (mutual) recursion
        params = []
        ptoks = []
        style = self.r()
        if style < 0.15:
            ptoks = ["void"]
        elif style < 0.3:
            ptoks = []
        else:
            for i in range(rng.randint(1, 3)):
                pt = rng.choice(TYPES)
                pn = "p%d" % i if self.r() < 0.7 else rng.choice(["x", "y", "val", "arr"]) + str(i)
                kind = self.r()
                byref = False
                size = None
                if kind < 0.3:
                    byref = True
                elif kind < 0.45:
                    sizes = [s for n, s in self.vars_of(self.globals, pt, array=True)] if self.typed else [5, 10]
                    if sizes:
                        size = rng.choice(sizes)
                if ptoks:
                    ptoks.append(",")
                ptoks += [pt] + (["&"] if byref else []) + [pn] + (["[", str(size), "]"] if size else [])
                params.append((pt, byref, pn, size))
        fscope = Scope(self.globals)
        for (pt, byref, pn, size) in params:
            fscope.vars[pn] = (pt, size)
        self.in_func = (ret, name)
        self.cur_calls = set()
        body = ["{"]
        inner = Scope(fscope)
        for _ in range(rng.randint(1, 4)):
            if self.r() < 0.3:
                dt, inits = self.declare(inner)
                body += dt
                for i in inits:
                    body += i
            else:
                body += self.stmt(inner, 2)
        if ret != "void" and self.typed:
            if self.r() < 0.3:
                body += ["if", "("] + toks(self.t_expr(inner, "bool", 2)) + [")", "return"] + wrap(self.t_expr(inner, ret, 2), 0) + [";"]
            body += ["return"] + wrap(self.t_expr(inner, ret, 2), 0) + [";"]
        elif not self.typed and self.r() < 0.4:
            body += ["return"] + toks(self.u_expr(inner, 1)) + [";"]
        body += ["}"]
        self.in_func = None
        self.calls[name] = self.cur_calls
        self.cur_calls = set()
        self.funcs[name] = (None if ret == "void" else ret, params)
        return [ret, name, "("] + ptoks + [")"] + body, name

    # ---------------------------------------------------------------- errors
    def error_unit(self, scope):
        """A user input containing one lexical / syntactic / semantic error (single line)."""
        rng = self.rng
        if self.typed:
            base = self.simple_stmt(scope)
        else:
            base = self.stmt(scope, 2)
        t = list(base)
        k = self.r()
        pos = rng.randint(0, max(0, len(t) - 1))
        if k < 0.3:
            t.insert(pos, rng.choice(["$", "@", "#", "`", "~", "\\", ". ", "'ab'"]))
        elif k < 0.65:
            t.insert(pos, rng.choice([")", "(", "]", "}", "else", "int", "*", ";", "=", "?", ":", "while", "++", ",", "12"]))
        else:
            bad = rng.choice(["undefinedVar", "Undef", "qq", "chArray1", "hello135"])
            if self.r() < 0.4:
                t = [bad, "=", "1", ";"] if self.r() < 0.5 else ["cout", "<<", bad, ";"]
            else:
                t.insert(pos, bad)
                t.insert(pos, "+")
        return t

    # ---------------------------------------------------------------- program
    def program(self, n=20):
        rng = self.rng
        units = []
        self.err_units = set()
        nl = 0.0 if self.typed else 0.06
        # global definitions first (P3/P4 need initialized data)
        for _ in range(rng.randint(2, 4)):
            dt, inits = self.declare(self.globals, local=False)
            units.append(render(dt, rng, newline_rate=nl, comment_rate=0.03))
            for i in inits:
                units.append(render(i, rng, newline_rate=0.0, comment_rate=0.02))
        for _ in range(n):
            r = self.r()
            if r < (0.12 if self.p == 2 else 0.25 if self.p == 4 else 0.0):
                f, name = self.function()
                units.append(render(f, rng, newline_rate=0.05 if self.p == 2 else 0.04, comment_rate=0.03,
                                    no_nl_before_paren=self.typed))
            elif r < (0.2 if self.p != 4 else 0.3):
                dt, inits = self.declare(self.globals, local=False)
                units.append(render(dt, rng, newline_rate=nl, comment_rate=0.02))
                for i in inits:
                    units.append(render(i, rng, newline_rate=0.0))
            elif r < (0.28 if self.p != 4 else 0.36):
                units.append(render(self.system_call(), rng, newline_rate=0.0))
            elif r < (0.42 if self.p != 4 else 0.46):
                self.err_units.add(len(units))
                units.append(render(self.error_unit(self.globals), rng, newline_rate=nl, comment_rate=0.0,
                                    no_nl_before_paren=True))
            else:
                s = self.stmt(self.globals, 3, top=True)
                units.append(render(s, rng, newline_rate=0.04, comment_rate=0.03, no_nl_before_paren=self.typed))
        if self.p == 4:
            for f in sorted(self.funcs):
                if self.r() < 0.5:
                    units.append('ListFunction( "%s" ) ;' % f)
        units.append(rng.choice(["Done();", "Done ( ) ;", "Done();\ncout << 1 ;", "Done   (  \n  ) \n     ;cout << 10 ;"]))
        return units

    def system_call(self):
        rng = self.rng
        r = self.r()
        gl = [n for n in self.globals.vars]
        if r < 0.3:
            return ["ListAllVariables", "(", ")", ";"]
        if r < 0.55:
            return ["ListAllFunctions", "(", ")", ";"]
        if r < 0.8 and gl:
            return ["ListVariable", "(", '"%s"' % rng.choice(gl), ")", ";"]
        if self.funcs and (self.p != 4 or self.with_dev):
            # P4: ListFunction only at the end (TEACHER_DEVIATIONS D-P4-LISTFUNC-CALL)
            return ["ListFunction", "(", '"%s"' % rng.choice(list(self.funcs)), ")", ";"]
        return ["ListAllVariables", "(", ")", ";"]

    def join(self, units):
        rng = self.rng
        out = []
        for i, u in enumerate(units):
            out.append(u)
            if i < len(units) - 1:
                if i in getattr(self, "err_units", ()):
                    out.append("\n")      # Proj3/4 p.1 (a): the line after an error line is not empty
                else:
                    out.append(rng.choice(["\n", "\n", "\n", "\n", " ", "\n\n", "  // c\n", " // x ; y\n"]))
        return "1\n" + "".join(out) + "\n"


def generate(project, seed, size=20, with_deviations=False):
    rng = random.Random(seed)
    g = P1Gen(rng, with_deviations) if project == 1 else LangGen(rng, project, with_deviations)
    units = g.program(size)
    return g, units
