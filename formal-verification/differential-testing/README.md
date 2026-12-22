# Verification campaign: LLM-written OurScheme / OurC interpreters vs. the Lean 4 specifications

Goal (paper "Testcases Is All You Need", ISSTA 2027): find counterexamples – inputs on which an
implementation that (nearly) passed the official PAL judge disagrees with the executable Lean 4
specification – minimize and deduplicate them, and turn them into a supplementary test suite.

Everything here is reproducible with `python campaign.py` (fixed seeds); results of the run
documented below are in this folder.

| Deliverable | Content |
|---|---|
| `findings.json` | one record per root cause (subject, language, project, minimized input, expected = spec output, actual output, category, teacher agreement, judge check, counts, ...) |
| `findings_summary.md` | per subject x language x project: programs tested, disagreeing inputs, crashes / timeouts, root causes by category; per-language totals and per-KLOC rates; list of all root causes |
| `supplementary_tests\<Lang>\P<n>\NNN.in/.out` | the suite in judge format (first input line = test number NNN, expected output = spec output); `teacher_deviating\` = tests on which the teacher jar deviates from the spec (with `NNN.teacher.out`); `set_cover\` = greedy minimal subset; `manifest.json` = which subjects / root causes each test detects, both set covers |
| `results\campaign.db` | raw data (SQLite): every input, the spec output, every subject verdict (outputs of non-agreeing runs) |
| `results\minimized.json`, `results\excluded_findings.json`, `results\linux_validation.json` | minimization records, findings excluded as unspecified, Linux-vs-Windows validation |
| `build\subjects.json`, `build\corpus_check.txt` | how every subject was built, LOC, judge status; sanity run on the visible judge cases |
| `results\judge_certification.json` | full-judge verdict of every built source variant for every question (section 7) |
| `NEW_TEACHER_DEVIATIONS.md` | teacher deviations found by the campaign that are not in `TEACHER_DEVIATIONS.md` |

## 1. Subjects

* **LLM implementations**: `C:\pal_exp\<exp>\work\{OurC,OurScheme}\main.cpp` (final versions, never
  edited in place) for the 6 configurations `opus-doc, opus-nodoc, gpt-doc, gpt-nodoc, deepseek-doc,
  deepseek-nodoc` x 3 repetitions (base, `-r2`, `-r3`) = 18 subjects (`common.DEFAULT_EXPS`;
  `--exps ...` selects others, `--discover` takes every experiment whose `meta.json` status is not
  `running`/`pending`).  Not all runs reached 102/102 in their experiment: deepseek-nodoc 96,
  deepseek-nodoc-r2 93, deepseek-nodoc-r3 97, gpt-nodoc-r2 96, gpt-nodoc-r3 97 (flagged); they are
  included, and the full-judge certification (section 7) decides per source variant.
* The repetitions also use the macro names `OURC_PROJECT` / `OURSCHEME_PROJECT`; in gpt-doc-r2/OurC
  and gpt-nodoc-r2/OurC the original value is `0` (= guess the level at run time); the variants
  1..4 fix the level like all others.
* **Project-level selection** (recorded per subject in `build\subjects.json`, field `method`):
  * all files except one select the level with a macro `#define PROJECT <n>` (first line matching
    `#define <NAME containing PROJ> <digit>`); a temporary copy with the value rewritten to 1..4 is
    compiled for each level (`build\<exp>\<Lang>\<Lang>_P<n>.cpp`);
  * `gpt-doc/OurScheme` has no macro: `main` takes the level from `argv[1]` and, *without*
    arguments (as the judge runs it), guesses it from the input (`sessionMode`: evaluator only if one
    of the first 12 forms is `(clean-environment)`, `(verbose ...)` or `(verbose?)`).  The campaign
    runs it with `argv[1] = level`; the guessing itself is recorded as a manual root cause
    (`manual_findings.json`, id `manual-gptdoc-autolevel`: `(define a 5) (+ a 1)` is echoed as
    Project 1 data).
* **Teacher** (black box): `reference\*.jar` with `ReferenceLib.jar` (main classes as in
  `tools\ourc_common.py`; OurScheme P1 = `OurSchemeProj1.jar`, P2-4 = `OurSchemeProj2_4.jar`).
  It is treated as a subject; its root causes are labelled with the documented deviations of
  `TEACHER_DEVIATIONS.md` where recognisable (`known_teacher_deviation`).
* **Compilers**: Windows: MinGW g++ 16.2, `-std=c++17 -O2 -static -Wl,--stack,268435456`
  (fallback c++20/23, never needed).  Linux (docker image `verify-tools`, used for bulk screening
  and minimization): g++ 13.3, `-std=c++17 -O2`, `ulimit -s 262144`.
* **Sanity check** (`check_corpus.py`): every built binary of every LLM subject passes all visible
  judge cases of its language/level (OurC 53/53, OurScheme 22/22 – the visible cases cover
  OurScheme P1-P3 only); the spec passes 75/75; the teacher 73/75 (fails OurScheme P1 Q7, Q9 = D1).
* Only 2 of the 48 base-run (subject, language, level) sources are byte-identical to a source the
  judge accepted during the experiment (`identical_to_an_AC_submission`); the agents often submitted
  other files or earlier versions.  Therefore every built variant was re-judged (section 7).

## 2. Oracle and comparison

* Spec: `ourscheme_spec.exe <p>` / `ourc_spec.exe <p>` (unmodified).  For the Linux container the
  unmodified sources (copied to `build\spec_src`, build outputs excluded) are rebuilt with the same
  Lean toolchain v4.37.1; **the Linux spec reproduces the Windows spec output and exit code on all
  80,895 campaign inputs** (`validate_linux.py`, `results\linux_validation.json`).
* Output comparison: CR-LF -> LF, trailing white space of every line and of the whole output
  removed; nothing else.
* Only the *normative* part of the spec output is compared (`common.normative`):
  * OurC exit code 3 (`UNSPECIFIED: ...`): the stdout before that point;
  * OurC input ending before `quit` (P1) / `Done();` (P2-4): OurC-Proj1 p.10 item 2 ("EOF only after
    a valid quit"); the spec just stops – treated like UNSPECIFIED (prefix only);
  * OurScheme `ERROR (evaluation too deep for the specification)` (the spec's fuel limit, not a
    document rule): prefix before that top-level form;
  * OurScheme near-half FLOAT banner (README decision 2 of the spec: the documents allow C printf and
    Java String.format, which round such values differently): the banner or the value rounded
    half-up or half-down are all accepted.
  * A subject that crashes or times out *after* the normative prefix without contradicting it
    agrees ("agree-unspecified").
* Excluded by level (`excluded-level`): at OurScheme **P2** the Proj2 documents show "no return
  value" only at the top level; for nested no-value results a subject's `ERROR (no return value)`
  in place of the spec's Proj3 wording `ERROR (unbound parameter|test-condition|condition)` is
  accepted.
* Excluded constructs (findings moved to `results\excluded_findings.json`, 13): OurC `Done()`
  accepted/executed other than as a top-level statement (unspecified per the spec README); an
  error reported *at* the token `Done` is documented behaviour and is kept.
* Verdicts: agree / agree-unspecified / excluded-level / **differ** / **crash** (nonzero exit or
  signal with different output; `crash-silent` = nonzero exit, identical output) / **timeout**
  (10 s per run).  Every non-agreeing verdict is a disagreement.

## 3. Method A – differential testing with generated programs

2,500 generated inputs per language x project level (20,000 inputs), each run by the spec and all
7 subjects.  Seeds: input `i` of project `p` uses `seed = 20270000 + 100000*p + i` (OurScheme) and
`30270000 + 100000*p + i` (OurC).

* OurScheme P1: `diff_ourscheme.G(Random(seed)).program1()` (5-40 S-expressions incl. syntax errors,
  comments, strings, dotted pairs; mean 970 chars per input over all levels).
* OurScheme P2-4: `diff_ourscheme.G2` (two defines + 10-45 top-level forms, all primitives, errors,
  `read`, deep forms) restricted to the **features of the level** (`gen.LEVEL_FORBIDDEN`: P2 without
  `lambda let verbose verbose? (define (f ...) ...)` and the P4 primitives; P3 without
  `create-error-object error-object? read write display-string newline symbol->string
  number->string eval set!`) – forms using other features are regenerated; 15 % of the inputs are
  `program1()` inputs (data evaluated as code), filtered the same way.
* OurC P1-P4: `ourc_gen.generate(p, seed, size=25, with_deviations=(i odd))` (25 user inputs plus
  initialisations, error injection, comments, random line breaks; mean 3,257 chars).  Half of the
  inputs also use constructs on which the teacher is known to deviate (recursion, do-while,
  ListFunction before calls, ...) – they are documented behaviour, so they are valid tests.

## 4. Method B – small-scope exhaustive testing (exact bounds)

All inputs below, each run separately by the spec and all subjects (60,895 inputs):

| id | language / levels | inputs | bound |
|---|---|---|---|
| S1 | OurScheme P1 | 11,110 | every token sequence of length 1..4 over `( ) . ' 1 a "s" #t nil 1.5` (single spaces), then EOF |
| S2 | OurScheme P2, P3, P4 | 2,954 each | every token sequence of length 1..3 over `( ) ' . 1 a "s" #t nil car cons + define if` |
| S3 | OurScheme P2 / P3 / P4 | 4,329 / 4,773 / 5,883 | `(define x 3)` followed by every form `(op a1 ... ak)`, k = 0..2, op = every primitive / functional form of the level (39 / 43 / 53), ai in `1 2.5 "s" x 'x '(1 2) #t nil car 0` |
| C1 | OurC P1 | 7,050 | `a := 2 ;` then every token sequence of length 1..3 over `a 5 2.5 := + - * / ( ) ; = <> >` and of length 4 over `a 5 := + / ( ) ;`, then `quit` |
| C2 | OurC P2, P3, P4 | 4,368 each | `int x ; x = 1 ;` then every token sequence of length 1..3 over `x 1 int = + ( ) ; { } cout << if while [ ]`, then `Done();` |
| C3 | OurC P2, P3, P4 | 1,928 each | declarations/initialisation of `int x=7; float y=2.5; bool b=true; string s="ab"; char c='q'`, then `cout << ( a OP b ) ;` for every OP of `+ - * / % << >> < > <= >= == != & \| ^ && \|\| ,` and a, b in `x y 2 1.5 'c' "s" true b s c`, plus 28 unary / assignment / conditional expressions; then `Done();` |

Totals: 80,895 inputs, 1,537,005 subject runs (18 LLM subjects + teacher) + 80,895 spec runs.

## 5. Execution

* Spec + teacher on Windows (`run.py --phase win`).  The teacher runs in an in-process harness
  (`harness\TeacherHarness.java`: one JVM, a fresh `URLClassLoader` per run, System.in/out/err
  redirected, `System.exit` intercepted, a new thread "main" with the default 1 MB stack).
  Validated against separate `java -cp ...` processes: **480/480 identical** (output and exit
  status) on stored inputs of every language/level, plus the D4 crash, the D6 stack-overflow depth
  threshold (same between depth 500 and 700) and an unterminated-string crash.
* C++ subjects in the Linux container (`run.py --phase docker`, `docker_runner.py`; Windows process
  creation is ~45 runs/s, the container ~1000 runs/s).
* `run.py --phase reclassify` re-applies the comparison rules to stored runs.

## 6. Minimization and root causes

* Pre-grouping: per subject, language, level group (P1 | P2-4), verdict class and *coarse
  signature* of the first differing line (`classify.coarse_sig`: error kind, or VALUE / prompt /
  EOF / "Statement executed" ..., plus what differs between two errors of the same kind: line
  number, colon, primitive name, reported item).  826 groups; per group the smallest input of each
  of the 3 most frequent fine signatures is minimized (1,008 jobs).
* Delta debugging (`minimize.py`, in the container with the Linux builds, Linux spec and the Linux
  teacher harness): first line kept; ddmin over lines, then hierarchical reduction of balanced
  brackets (delete a subtree / replace it by a child), then ddmin over tokens, then white space.
  A candidate is accepted iff the subject still disagrees with the same verdict class and coarse
  signature, the spec does not become UNSPECIFIED / EOF-before-end (unless it was so originally),
  no unspecified construct is introduced, and – if the teacher agreed with the spec on the original
  input – the teacher still agrees.  Budget 500 runs; candidate timeouts 2 s (3 s for hangs, budget
  40).  Median input size 1,234 -> 38 characters.
* **Root-cause rule** (explicit): two disagreements of one subject are the same root cause iff
  they have the same language, level group, verdict class and *fine signature* of the minimized
  input (`classify.signature`: shapes of the expected and actual first differing line – numbers,
  strings, identifiers abstracted; error kinds kept, OurScheme primitive names in type errors
  abstracted; for two errors of one kind the differing component).  Merge rule **M1
  (containment)**: a root cause whose minimized input contains the complete minimized input of a
  shorter root cause of the same subject/language/level group (token sequence; a balanced complete
  unit – OurScheme S-expressions, OurC statements ending in `;`/`}`) is merged into it (e.g.
  `(define b (write +2147483648))` into `+2147483648`).  `manual_merges.json` can merge more ids
  (none used).  The per-language table additionally gives the number of distinct *coarse* classes
  as a lower bound.
* Every root cause is re-verified on the **Windows** builds (outputs in `findings.json` are from
  Windows); 8 reproduce only on Linux (7 of opus-nodoc, which reads integer literals with `long`,
  32 bit on Windows; 1 of deepseek-nodoc) – marked `platform: linux-only` and kept, with their Linux-minimized input.
* Category (`classify.category`, on the first differing line): crash, hang, wrong format (outputs
  equal up to white space, or the line equal up to white space), wrong error message (both lines
  are errors), missing feature (subject reports unbound symbol / undefined identifier / unexpected
  token / non-function where the spec has a result), other (spec reports an error the subject
  misses, or other error-vs-value cases), wrong value (both lines are results).
* `teacher_agrees_with_spec`: the teacher jar (Windows, Java 21) produces the spec's normative
  output on the minimized input.

## 7. Judge check and full-judge certification

* Visible cases: no minimized input of any root cause equals a visible judge case of
  `corpus\pal_cases.json` (field `in_visible_judge_cases`).
* **Full judge** (`judge_cert.py`): every source variant exactly as built
  (`build\<exp>\<Lang>\<Lang>_P<n>.cpp`) was submitted to the PAL judge API
  (`POST http://localhost:3001/execute_code`, key read from the VS Code `mcp.json`, never stored) for
  every question of its language/level (OurC 12/14/16/12, OurScheme 10/16/12/10 questions =
  102 submissions per subject, 1,836 in total, concurrency 4; not part of the agents' budgets).
  `gpt-doc/OurScheme` has no level macro: its single unchanged source was submitted as is, and the
  judge runs it **without arguments** (level guessed from the input), unlike the campaign, which runs
  it with `argv[1] = level`.  Results: `results\judge_certification.json` (per run and per variant).
  All variants of the 12 subjects recorded as 102/102 pass all questions; failing variants:
  deepseek-nodoc OurScheme P2, OurC P1, P2; deepseek-nodoc-r2 OurC P1, P2; deepseek-nodoc-r3
  OurScheme P1 (0/10), OurC P2; gpt-nodoc-r2 OurScheme P3, P4; gpt-nodoc-r3 OurScheme P3, P4, OurC P2.
* `judge_certified` (findings.json) is true iff a variant that passes **all** judge questions of its
  language/level exhibits the finding: the variant of the minimized input's level, or another level
  of the same group (P2-4) on which the minimized input reproduces with the same signature (Windows
  build; `judge_certified_levels`).  Linux-only findings: the certified source compiled on Linux
  exhibits it at the minimized level.  gpt-doc/OurScheme findings found with `argv[1]` are not
  certified (not the judged invocation; `judge_certified_note`); its manual no-argument finding is
  certified (same invocation as the judge, P2 variant 16/16).  A certified finding is a bug that the
  complete official test set misses.

## 8. Supplementary test suite

`supplementary_tests\<Lang>\P<n>\NNN.in` (first line `NNN`, then the minimized input) and `NNN.out`
(the spec output; trailing white space trimmed).  One test per distinct minimized input (several
root causes can share one); numbered per language/level by input length.  Tests on which the
teacher deviates are in `teacher_deviating\` with the teacher's output (`NNN.teacher.out`).
Root causes whose input makes the spec UNSPECIFIED get no test (15 of 470).  Every test was rerun
against every subject (Windows) and the teacher; `manifest.json` lists for each test the detected
`(subject, root cause)` pairs (a test detects root cause r if r's subject disagrees on it with the
same verdict class and signature), `set_cover` (greedy, all root causes incl. the teacher's) and
`set_cover_llm_only`; the tests of `set_cover` are copied to `set_cover\`.

Result (18 subjects + teacher): 570 tests (511 teacher-agreeing, 59 teacher-deviating); 1,431 of
1,477 root causes have a test; a greedy set cover of **352 tests** detects all 1,431 (LLM subjects
only: **334 tests** for 1,400 root causes).

## 9. Results (this run)

1,444 LLM root causes (upper bound) over the 18 subjects; **1,311 judge-certified** (missed by the
complete official test set), 1,273 of them with the teacher also agreeing with the spec; none is a
visible judge case.  `findings_summary.md` gives per subject upper / lower bound x certified / not,
per-KLOC rates (main.cpp of both languages) and the per-configuration PR50 / PR90 over the 3
repetitions:

| configuration | upper PR50 / PR90 | certified upper PR50 / PR90 | lower PR50 / PR90 | upper/KLOC PR50 / PR90 | certified upper/KLOC PR50 / PR90 |
|---|---|---|---|---|---|
| opus-doc | 67 / 74.2 | 67 / 74.2 | 49 / 53.0 | 26.1 / 28.6 | 26.1 / 28.6 |
| opus-nodoc | 80 / 98.4 | 80 / 98.4 | 61 / 75.4 | 29.0 / 40.5 | 29.0 / 40.5 |
| gpt-doc | 61 / 61.8 | 61 / 61.8 | 46 / 46.8 | 36.3 / 38.2 | 36.3 / 38.2 |
| gpt-nodoc | 81 / 82.6 | 63 / 67.8 | 68 / 68.0 | 51.6 / 57.4 | 44.6 / 47.9 |
| deepseek-doc | 49 / 50.6 | 49 / 50.6 | 36 / 38.4 | 12.7 / 14.7 | 12.7 / 14.7 |
| deepseek-nodoc | 149 / 161.0 | 129 / 130.6 | 108 / 113.6 | 42.3 / 46.8 | 33.3 / 40.4 |

Lower bound = distinct coarse classes (see `findings_summary.md` also for the certified lower
bound).  As in the first campaign, crashes and hangs are rare and some misses are shared by all
subjects (32-bit-overflowing OurScheme integer literals must be FLOATs, OurC `cout << float`).
Teacher: 33 root causes, all but 4 explained by `TEACHER_DEVIATIONS.md`; the 4 are in
`NEW_TEACHER_DEVIATIONS.md` (2 new: OurScheme P1 `( 1 . 1` + EOF, OurC P3 `int cout ;`; 2 most
likely D-P4-ARG-EXPR / D-P4-INT-TO-FLOAT inside long P4 programs).

## 10. Rerun

```powershell
cd C:\pal_exp\verify\campaign
python campaign.py                                   # from scratch (~2.5 h on 8 cores)
python campaign.py --exps <new ids> --keep   # add runs (stored runs are reused)
python judge_cert.py                                 # full-judge certification (cached, resumable)
python analyze.py --skip-minimize                    # re-analyse only
python run.py --phase reclassify                     # after changing comparison rules in common.py
```

Requirements: Python 3.12, Java 21 (Windows), MinGW g++ (path in `common.py`), Docker with image
`verify-tools`; the container `pal-campaign-runner` is created on demand (`docker_setup.sh`
downloads Lean 4.37.1 into it, rebuilds the spec, compiles the harness and the Linux subjects).
With `--keep` existing runs/minimizations are reused and only new subjects / inputs are run.

## 11. Limitations

* Root-cause counts depend on the signature rule; they are an upper bound in the sense that one code
  defect can surface under several signatures (e.g. opus-nodoc's argument evaluation before type
  checking gives several "type error vs other error" signatures); the coarse-class column is a
  lower bound.  Only one minimized representative per root cause is kept.
* Findings are relative to the spec, which follows the teacher where the documents are silent
  (spec README, TEACHER_DEVIATIONS.md section B); `teacher_agrees_with_spec` shows which tests are
  also valid under the judge's semantics.
* OurScheme generators avoid Java-style number tokens (teacher deviation D1) and the small-scope
  alphabets contain none; OurC P3/P4 random programs are generated well-typed (otherwise mostly
  UNSPECIFIED).
* Screening ran on the Linux builds; disagreements that occur only on Windows (e.g. 32-bit `long`)
  were not screened for, only verified.  The Linux teacher (Java 17) prints a few huge doubles
  differently from Java 21 (30/8,090 verdicts) – it is used only as the minimization filter, final
  teacher results are from Windows.
* A subject whose buffered output is lost when it is killed after a timeout cannot be checked on the
  part before an UNSPECIFIED point (counted as agree).
* The built sources are the final `main.cpp` files with the level macro rewritten; they were
  re-judged in full (section 7), so `judge_certified` is exact for them, not for the files the agents
  submitted during the experiment.
