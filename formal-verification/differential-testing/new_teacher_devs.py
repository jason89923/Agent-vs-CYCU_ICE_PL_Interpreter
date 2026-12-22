"""Writes NEW_TEACHER_DEVIATIONS.md: teacher root causes not explained by TEACHER_DEVIATIONS.md
(findings.json, subject 'teacher', known_teacher_deviation = null), with the inputs re-minimized
with a larger budget (results\\teacher_new_min.json)."""
import json
import os

from common import CAMPAIGN, first_diff, norm

NOTES = {
    "895462d891": "New. For the first definition of a variable named `cout` the teacher prints `New definition of "
                  "cout entered ...` (as if `cout` were already a defined identifier in its symbol table); the spec "
                  "treats it as a first definition (`Definition of cout entered ...`). To be reviewed by the spec "
                  "authors: the documents use `cout` only in `cout <<` statements.",
    "e0f3cce00b": "New. End of input inside a dotted pair: the documents (OurSchemeProj1 p.3, HowTo p.2) "
                  "prescribe `ERROR (no more input) : END-OF-FILE encountered`; the teacher reports an "
                  "unexpected token with the impossible position `Line -1 Column 1` and an empty token.",
    "600b858f58": "Most likely the known D-P4-ARG-EXPR (argument `v1 + z [ 1 ]` passed as its leading operand "
                  "`v1`): the probe `float z ; z = 100.5 ; int v ; v = 0 ; void F( float x ) { cout << x ; } "
                  "F( v + z ) ;` prints `0` with the teacher (spec: `100.500`). Not recognised automatically "
                  "because of the subsequent loop output.",
    "a6e902aec7": "Unexplained, not isolated (long P4 program, budget exhausted). Probably D-P4-INT-TO-FLOAT "
                  "(`b1 = ( 0.5 ) * ( val *= b1 ) - ( 6 ) / 0.5` with an int >= 2^24 promoted through single "
                  "precision) whose effect is then propagated through 32-bit overflow; simple probes of the "
                  "compound assignments alone agree.",
}


def main():
    F = json.load(open(os.path.join(CAMPAIGN, "findings.json"), encoding="utf-8"))
    mp = os.path.join(CAMPAIGN, "results", "teacher_new_min.json")
    mins = json.load(open(mp, encoding="utf-8")) if os.path.exists(mp) else {}
    L = ["# Teacher deviations not listed in TEACHER_DEVIATIONS.md\n",
         "Teacher root causes of the campaign whose disagreement with the spec is not recognised as one of the "
         "documented deviations (findings.json: subject `teacher`, `known_teacher_deviation: null`). Inputs are "
         "the minimized inputs (first line = test number); expected = spec output.  Two are new, two are most "
         "likely manifestations of documented ones.\n"]
    for f in F:
        if f["subject"] != "teacher" or f.get("known_teacher_deviation"):
            continue
        m = mins.get(f["id"], {})
        inp = m.get("input", f["input"])
        spec = m.get("spec", f["expected_output"])
        tch = m.get("teacher", f.get("teacher_output") or f["actual_output"])
        fd = first_diff(norm(spec), tch) or (0, "", "")
        L.append("## %s - %s Project %d\n" % (f["id"], f["language"], f["project"]))
        L.append(NOTES.get(f["id"], "Unexplained.") + "\n")
        L.append("Input:\n\n```text\n%s```\n" % inp)
        L.append("First differing output line (line %d):\n\n```text\nspec   : %s\nteacher: %s\n```\n" % (
            fd[0] + 1, fd[1][:300], fd[2][:300]))
        if len(norm(spec)) < 1500:
            L.append("Spec output:\n\n```text\n%s\n```\n\nTeacher output:\n\n```text\n%s\n```\n" % (norm(spec), norm(tch)))
    open(os.path.join(CAMPAIGN, "NEW_TEACHER_DEVIATIONS.md"), "w", encoding="utf-8").write("\n".join(L))


if __name__ == "__main__":
    main()
