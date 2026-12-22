"""Differential testing of the Lean OurC specification.

(a) runs the spec on every OurC case of pal_cases.json and compares with the judge answer;
(b) generates random OurC inputs per project level (tools/ourc_gen.py) and compares the spec with
    the teacher's jar of the same project.

Outcome classes for generated inputs:
  agree                  identical output (trailing white space ignored, as the judge does)
  unspecified            the spec reports that the run reaches behaviour the documents leave
                         unspecified (exit code 3); the outputs are compared only up to that point
  teacher-warning        the teacher refuses to round a float tie (prints ERROR-WARNING); the spec
                         prints the document's rounding (OurC-Proj1 p.11 item 5)
  teacher-failure        the teacher crashed or timed out (no "exited" line) where the spec did not
  disagree               anything else -> saved under spec/OurC/disagreements/

usage: python diff_ourc.py [--corpus-only] [--n N] [--projects 1,2,3,4] [--seed S] [--size K]
"""
import argparse, json, os, re, sys, time, difflib, shutil, subprocess
from concurrent.futures import ThreadPoolExecutor
from ourc_common import *
import ourc_gen

DIS_DIR = os.path.join(SPEC_DIR, "disagreements")


def run_spec_rc(project, text, timeout=120):
    try:
        p = subprocess.run([SPEC_EXE, str(project)], input=text.encode("utf-8"), capture_output=True, timeout=timeout)
        return p.stdout.decode("utf-8", errors="replace"), p.returncode, p.stderr.decode("utf-8", errors="replace")
    except subprocess.TimeoutExpired as e:
        return (e.stdout or b"").decode("utf-8", errors="replace"), -1, "TIMEOUT"


def strip_prompt(s):
    s = norm(s)
    return s[:-1].rstrip() if s.endswith(">") else s


KNOWN = [
    # (id, project, transformation of the spec output reproducing the documented teacher deviation)
    ("D-P4-FUNC-REDEF", 4, lambda s: re.sub(r"New definition of (\w+)\(\) entered", r"Definition of \1() entered", s)),
    ("D-LISTVAR-BOOLEAN", 0, lambda s: re.sub(r"(?m)^(> )?bool (\w+( ?\[ \S+ \])? ;)$", r"\1boolean \2", s)),
]


def apply_known(project, s):
    """Apply every known-deviation transformation that applies to the project."""
    used = []
    for (ident, p, f) in KNOWN:
        if p in (0, project):
            s2 = f(s)
            if s2 != s:
                used.append(ident)
            s = s2
    return s, used


NUM = re.compile(r"-?\d+(?:\.\d+)?")


def float32_promotion_only(t, s):
    """D-P4-INT-TO-FLOAT: the outputs differ only in numbers of magnitude >= 2^24 whose relative
    difference is below 1e-6 (the P4 teacher promotes int to float through single precision)."""
    tl, sl = t.split("\n"), s.split("\n")
    if len(tl) != len(sl):
        return False
    seen = False
    for a, b in zip(tl, sl):
        if a == b:
            continue
        if NUM.sub("#", a) != NUM.sub("#", b):
            return False
        for x, y in zip(NUM.findall(a), NUM.findall(b)):
            if x != y:
                fx, fy = float(x), float(y)
                if max(abs(fx), abs(fy)) < 2 ** 24 or abs(fx - fy) > 1e-6 * max(abs(fx), abs(fy)):
                    return False
                seen = True
    return seen


def known_deviation(project, t, s):
    s2, used = apply_known(project, s)
    if used and norm(s2) == t:
        return "+".join(used)
    if project == 4 and float32_promotion_only(t, norm(s2)):
        return "+".join(used + ["D-P4-INT-TO-FLOAT"])
    return None


WARN = re.compile(r"\[\[\[\[\[=+ ERROR-WARNING -+ >>>>>>>(-?\d+\.\d+)<<<<<< -+ ERROR-WARNING =+\]\]\]\]\]")


def warnings_match(t, s):
    """The teacher output equals the spec output, except that where the teacher printed its
    rounding warning for a (near-)tie value v the spec printed v rounded up or down to 3 decimals."""
    from decimal import Decimal, ROUND_HALF_UP, ROUND_HALF_DOWN
    parts = WARN.split(t)
    rx = ""
    for i, part in enumerate(parts):
        if i % 2 == 0:
            rx += re.escape(part)
        else:
            v = Decimal(part)
            c = {str(v.quantize(Decimal("0.001"), rounding=r)) for r in (ROUND_HALF_UP, ROUND_HALF_DOWN)}
            c |= {x[1:] if x.startswith("-0.000") else x for x in c} | {"-" + x for x in c if x == "0.000"}
            rx += "(?:" + "|".join(re.escape(x) for x in c) + ")"
    return re.fullmatch(rx, s, re.S) is not None


def classify(project, t_out, s_out, s_rc):
    t, s = norm(t_out), norm(s_out)
    if s_rc == 3:
        sp = strip_prompt(s)
        sp2 = strip_prompt(apply_known(project, s)[0])
        return "unspecified" if (t.startswith(sp) or t.startswith(sp2)) else "unspecified-prefix-differs"
    if t == s:
        return "agree"
    if "ERROR-WARNING" in t:
        # D-ROUND-TIE: put the document's half-up rounding where the teacher refused to print
        if warnings_match(t, s) or warnings_match(t, norm(apply_known(project, s)[0])):
            return "teacher-warning"
    k = known_deviation(project, t, s)
    if k:
        return "known-deviation:" + k
    if "<<TIMEOUT>>" in t_out:
        return "teacher-failure"
    end = "Program exits..." if project == 1 else "Our-C exited ..."
    s2 = norm(apply_known(project, s)[0])
    if s.endswith(end) and not t.endswith(end) and s2.startswith(strip_prompt(t)):
        return "teacher-failure"
    return "disagree"


def corpus():
    ok = tot = 0
    fails = []
    for c in load_cases():
        tot += 1
        out, rc, err = run_spec_rc(c["project"], c["input"])
        if norm(out) == norm(clean_answer(c["answer"])):
            ok += 1
        else:
            fails.append((c["project"], c["question"], c["test_no"]))
    print("corpus: %d/%d OurC judge cases pass" % (ok, tot))
    for f in fails:
        print("   FAIL P%d Q%d T%d" % f)
    return ok, tot


def both(project, text):
    with ThreadPoolExecutor(2) as ex:
        ft = ex.submit(run_teacher, project, text)
        fs = ex.submit(run_spec_rc, project, text)
        return ft.result(), fs.result()


def reduce_units(project, units, budget=40, want="disagree"):
    """Greedy unit removal keeping the outcome class `want` (units joined by newlines)."""
    def bad(us):
        text = "1\n" + "\n".join(us) + "\n"
        t, (s, rc, _) = both(project, text)
        return classify(project, t, s, rc) == want
    if not bad(units):
        return None
    cur = list(units)
    i = 0
    while i < len(cur) - 1 and budget > 0:
        cand = cur[:i] + cur[i + 1:]
        budget -= 1
        if bad(cand):
            cur = cand
        else:
            i += 1
    return cur


def save(project, seed, text, t_out, s_out, s_err, reduced, sub=""):
    d = os.path.join(DIS_DIR, sub, "P%d_seed%d" % (project, seed))
    os.makedirs(d, exist_ok=True)
    open(os.path.join(d, "input.txt"), "w", encoding="utf-8", newline="").write(text)
    open(os.path.join(d, "teacher.txt"), "w", encoding="utf-8", newline="").write(t_out)
    open(os.path.join(d, "spec.txt"), "w", encoding="utf-8", newline="").write(s_out + ("\n[stderr] " + s_err if s_err else ""))
    diff = difflib.unified_diff(norm(t_out)[:100000].split("\n"), norm(s_out)[:100000].split("\n"), "teacher", "spec", lineterm="", n=2)
    open(os.path.join(d, "diff.txt"), "w", encoding="utf-8", newline="").write("\n".join(diff))
    if reduced:
        rtext = "1\n" + "\n".join(reduced) + "\n"
        t2, (s2, rc2, e2) = both(project, rtext)
        open(os.path.join(d, "reduced_input.txt"), "w", encoding="utf-8", newline="").write(rtext)
        open(os.path.join(d, "reduced_teacher.txt"), "w", encoding="utf-8", newline="").write(t2)
        open(os.path.join(d, "reduced_spec.txt"), "w", encoding="utf-8", newline="").write(s2)
    return d


def one(args):
    project, seed, size, with_dev = args
    g, units = ourc_gen.generate(project, seed, size, with_dev)
    text = g.join(units)
    t_out, (s_out, rc, err) = both(project, text)
    cls = classify(project, t_out, s_out, rc)
    return project, seed, units, text, t_out, s_out, rc, err, cls


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--corpus-only", action="store_true")
    ap.add_argument("--n", type=int, default=100, help="generated inputs per project")
    ap.add_argument("--projects", default="1,2,3,4")
    ap.add_argument("--seed", type=int, default=1)
    ap.add_argument("--size", type=int, default=20, help="units per generated input")
    ap.add_argument("--jobs", type=int, default=6)
    ap.add_argument("--with-deviations", action="store_true", help="also generate known teacher-defect constructs")
    ap.add_argument("--no-reduce", action="store_true")
    ap.add_argument("--keep", action="store_true", help="keep previous disagreement folders")
    ap.add_argument("--save-explained", action="store_true", help="also save teacher-failure cases (under explained/)")
    ap.add_argument("--reduce", nargs=2, type=int, metavar=("PROJECT", "SEED"),
                    help="regenerate one input and reduce it keeping the class given by --want")
    ap.add_argument("--want", default="disagree")
    a = ap.parse_args()

    if a.reduce:
        project, seed = a.reduce
        g, units = ourc_gen.generate(project, seed, a.size, a.with_deviations)
        red = reduce_units(project, units, budget=400, want=a.want)
        if red is None:
            print("class %s not reproduced with newline-joined units" % a.want)
            return
        text = "1\n" + "\n".join(red) + "\n"
        t, (s, rc, err) = both(project, text)
        print(text)
        print("----- teacher"); print(t)
        print("----- spec"); print(s, err)
        return

    corpus()
    if a.corpus_only:
        return
    if not a.keep and os.path.isdir(DIS_DIR):
        shutil.rmtree(DIS_DIR)
    os.makedirs(DIS_DIR, exist_ok=True)
    projects = [int(x) for x in a.projects.split(",")]
    jobs = [(p, a.seed * 100000 + p * 10000 + i, a.size, a.with_deviations) for p in projects for i in range(a.n)]
    stats = {p: {} for p in projects}
    disagreements = []
    t0 = time.time()
    with ThreadPoolExecutor(a.jobs) as ex:
        for res in ex.map(one, jobs):
            project, seed, units, text, t_out, s_out, rc, err, cls = res
            stats[project][cls] = stats[project].get(cls, 0) + 1
            if cls in ("disagree", "unspecified-prefix-differs"):
                disagreements.append(res)
            elif cls == "teacher-failure" and a.save_explained:
                save(project, seed, text, t_out, s_out, err, None, sub="explained")
            if cls.startswith("unspecified"):
                stats[project].setdefault("_unspec_reasons", {})
                reason = err.strip().replace("UNSPECIFIED: ", "")[:60]
                stats[project]["_unspec_reasons"][reason] = stats[project]["_unspec_reasons"].get(reason, 0) + 1
    for (project, seed, units, text, t_out, s_out, rc, err, cls) in disagreements:
        red = None if a.no_reduce or cls != "disagree" else reduce_units(project, units)
        d = save(project, seed, text, t_out, s_out, err, red)
        print("saved", d)
    print("\n=== generated inputs: spec vs teacher (%.0fs) ===" % (time.time() - t0))
    summary = {}
    for p in projects:
        st = stats[p]
        n = sum(v for k, v in st.items() if not k.startswith("_"))
        ag = st.get("agree", 0)
        expl = sum(v for k, v in st.items() if k.startswith(("teacher-", "unspecified", "known-")) and k != "unspecified-prefix-differs")
        print("P%d: %d inputs, agree %d (%.1f%%), explained %d, disagree %d   %s" % (
            p, n, ag, 100.0 * ag / max(n, 1), expl, st.get("disagree", 0) + st.get("unspecified-prefix-differs", 0),
            {k: v for k, v in st.items() if not k.startswith("_")}))
        if "_unspec_reasons" in st:
            print("     unspecified reasons:", st["_unspec_reasons"])
        summary["P%d" % p] = st
    json.dump(summary, open(os.path.join(DIS_DIR, "summary.json"), "w"), indent=1)


if __name__ == "__main__":
    main()
