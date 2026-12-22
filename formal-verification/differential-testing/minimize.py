"""Delta debugging (ddmin) of disagreement inputs on the Windows builds.

The first line (test number) is kept; the rest is reduced first line-wise, then token-wise.
A candidate is accepted iff
  * the subject still disagrees with the spec with the same verdict class (differ / crash /
    timeout) and the same signature of the first differing output line (classify.signature),
  * the spec run is not UNSPECIFIED (OurC exit code 3) unless the original one was,
  * if the teacher agreed with the spec on the original input, it still agrees (so that the
    minimized input stays a valid test under the teacher/judge semantics).
"""
import re
import threading

from common import compare, is_unspecified, run, subject_cmd, SPEC_EXE
from classify import coarse_sig, signature, unspecified_construct
import teacher

OK_VERDICTS = ("agree", "agree-unspecified", "excluded-level")
TOKEN_RE = {
    "OurScheme": re.compile(r'"(?:\\.|[^"\\\n])*"?|;[^\n]*|\s+|[()\']|[^\s()\'"]+'),
    "OurC": re.compile(r'"(?:\\.|[^"\\\n])*"?|\'(?:\\.|[^\'\\\n])*\'?|//[^\n]*|\s+|[A-Za-z_0-9.]+|[^\sA-Za-z_0-9.]'),
}


class Runner:
    """Cached executions on Windows."""

    def __init__(self, subjects):
        self.subjects = subjects
        self.cache = {}
        self.lock = threading.Lock()

    def get(self, who, lang, project, text, timeout=10.0):
        key = (who, lang, project, text)
        with self.lock:
            if key in self.cache:
                return self.cache[key]
        if who == "spec":
            r = run([SPEC_EXE[lang], str(project)], text, timeout=60)
        elif who == "teacher":
            r = teacher.pool().run(lang, project, text, timeout)
        else:
            r = run(subject_cmd(self.subjects, who, lang, project), text, timeout)
        with self.lock:
            if len(self.cache) > 20000:
                self.cache.clear()
            self.cache[key] = r
        return r

    def judge(self, sid, lang, project, text, timeout=10.0):
        """(verdict, (coarse signature, fine signature), spec, subj)"""
        spec = self.get("spec", lang, project, text)
        subj = self.get(sid, lang, project, text, timeout)
        v, _ = compare(lang, project, spec, subj)
        if v in OK_VERDICTS:
            return v, None, spec, subj
        sig, _, e, a = signature(lang, spec, subj, v, project)
        return v, (coarse_sig(v, e, a), sig), spec, subj


def vclass(v):
    return {"crash-silent": "crash"}.get(v, v)


def ddmin(units, test, budget):
    """Zeller's ddmin on a list; test(list) -> bool.  budget = max number of test calls."""
    calls = [0]

    def t(us):
        if calls[0] >= budget:
            return False
        calls[0] += 1
        return test(us)

    n = 2
    while len(units) >= 2:
        chunk = max(1, len(units) // n)
        subsets = [units[i:i + chunk] for i in range(0, len(units), chunk)]
        reduced = False
        for i, s in enumerate(subsets):
            if t(s):
                units, n, reduced = s, 2, True
                break
        if not reduced:
            for i in range(len(subsets)):
                comp = [u for j, s in enumerate(subsets) if j != i for u in s]
                if t(comp):
                    units, n, reduced = comp, max(n - 1, 2), True
                    break
        if not reduced:
            if n >= len(units):
                break
            n = min(len(units), 2 * n)
        if calls[0] >= budget:
            break
    # final one-by-one pass
    i = 0
    while i < len(units) and len(units) > 1 and calls[0] < budget:
        cand = units[:i] + units[i + 1:]
        if t(cand):
            units = cand
        else:
            i += 1
    return units, calls[0]


def tokens_with_ws(lang, body):
    toks = TOKEN_RE[lang].findall(body)
    units = []
    for tk in toks:
        if tk.isspace() and units:
            units[-1] += tk
        elif tk.isspace():
            units.append(tk)
        else:
            units.append(tk)
    return units


BRACKETS = {"OurScheme": {"(": ")"}, "OurC": {"(": ")", "{": "}", "[": "]"}}


def tree_nodes(lang, units):
    """Balanced bracket ranges [i, j) over the token units (a Scheme quote prefix is attached to the
    following node); returned largest first."""
    pairs = BRACKETS[lang]
    closers = {v: k for k, v in pairs.items()}
    stack, nodes = [], []
    for i, u in enumerate(units):
        t = u.strip()
        if t in pairs:
            stack.append((t, i))
        elif t in closers and stack and stack[-1][0] == closers[t]:
            _, j = stack.pop()
            start = j
            if lang == "OurScheme" and start > 0 and units[start - 1].strip() == "'":
                start -= 1
            nodes.append((start, i + 1))
    if lang == "OurScheme":
        for i, u in enumerate(units):
            t = u.strip()
            if t and t not in ("(", ")", "'") and not t.startswith(";"):
                start = i - 1 if i > 0 and units[i - 1].strip() == "'" else i
                nodes.append((start, i + 1))
    nodes.sort(key=lambda n: (-(n[1] - n[0]), n[0]))
    return nodes


def tree_reduce(lang, units, test, budget):
    """Hierarchical reduction: delete a balanced subtree, or replace it by one of its direct
    children (hoisting), until no single step succeeds (or the budget is exhausted)."""
    calls = 0
    changed = True
    while changed and calls < budget:
        changed = False
        nodes = tree_nodes(lang, units)
        for (i, j) in nodes:
            if calls >= budget:
                break
            cand = units[:i] + units[j:]
            calls += 1
            if cand and test(cand):
                units, changed = cand, True
                break
            inner = [n for n in nodes if n[0] >= i and n[1] <= j and n != (i, j) and n[1] - n[0] < j - i]
            direct = [n for n in inner if not any(m != n and m[0] <= n[0] and n[1] <= m[1] and m in inner for m in inner)]
            for (a, b) in direct[:6]:
                if calls >= budget:
                    break
                cand = units[:i] + units[a:b] + units[j:]
                calls += 1
                if test(cand):
                    units, changed = cand, True
                    break
            if changed:
                break
    return units, calls


def minimize(R, sid, lang, project, text, budget=400, timeout=10.0):
    """Returns dict(text, verdict, sig, calls, reproduced)."""
    v0, sig0, spec0, _ = R.judge(sid, lang, project, text, timeout)
    if v0 in OK_VERDICTS:
        return {"reproduced": False, "text": text, "verdict": v0, "sig": None, "calls": 1}
    # candidates: short timeouts (subject runs take milliseconds; ddmin candidates often loop)
    if vclass(v0) == "timeout":
        timeout, budget = 3.0, min(budget, 40)
    else:
        timeout = 2.0
    spec_unspec0 = is_unspecified(lang, project, spec0)
    teacher_ok0 = False
    if sid != "teacher":
        tv = compare(lang, project, spec0, R.get("teacher", lang, project, text))[0]
        teacher_ok0 = tv in OK_VERDICTS
    head, _, body = text.partition("\n")

    def test_text(t):
        v, sig, spec, _ = R.judge(sid, lang, project, t, timeout)
        if unspecified_construct(lang, project, t, spec["out"]):
            return False
        if vclass(v) != vclass(v0) or sig is None or sig[0] != sig0[0]:
            return False
        if not spec_unspec0 and is_unspecified(lang, project, spec):
            return False
        if teacher_ok0:
            tv = compare(lang, project, spec, R.get("teacher", lang, project, t))[0]
            if tv not in OK_VERDICTS:
                return False
        return True

    lines = body.split("\n")
    if lines and lines[-1] == "":
        lines = lines[:-1]
    calls = 0
    lines, c = ddmin(lines, lambda ls: test_text(head + "\n" + "\n".join(ls) + "\n"), budget // 2)
    calls += c
    cur_body = "\n".join(lines) + "\n"
    units = tokens_with_ws(lang, cur_body)
    if len(units) > 1:
        units, c = tree_reduce(lang, units, lambda us: test_text(head + "\n" + "".join(us)), (budget - calls) // 2)
        calls += c
    if len(units) > 1:
        units, c = ddmin(units, lambda us: test_text(head + "\n" + "".join(us)), budget - calls)
        calls += c
        cur_body = "".join(units)
    # cosmetic: collapse runs of blank space when the behaviour is unchanged
    cand = re.sub(r"[ \t]+", " ", cur_body)
    if cand != cur_body and test_text(head + "\n" + cand):
        cur_body = cand
    final = head + "\n" + cur_body
    if not final.endswith("\n"):
        final += "\n"
        if not test_text(final):
            final = final[:-1]
    v, sig, _, _ = R.judge(sid, lang, project, final, 10.0 if vclass(v0) != "timeout" else timeout)
    return {"reproduced": True, "text": final, "verdict": v, "sig": sig[1] if sig else None,
            "coarse_sig": sig[0] if sig else None, "calls": calls,
            "teacher_ok_preserved": teacher_ok0}
