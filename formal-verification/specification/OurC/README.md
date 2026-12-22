# OurC executable specification (Lean 4)

An executable, document-derived specification of the OurC interpreter assignment
(Projects 1–4), to be used as the reference oracle for verifying C++ implementations.

* Sources of truth: `experiment\docs\OurC\*.md` (cited in the doc comments as
  *document p.N*: `Our-C-Grammar` = Grammar, `OurC-Proj1` = Proj1, … `OurC-Proj234-Overview` = Overview).
* The teacher jars were used only as black boxes (run on inputs, outputs compared); see
  `TEACHER_DEVIATIONS.md` for every place where the teacher and the documents differ.

## Build and run

```powershell
$env:PATH = "C:\Users\jason-lc.ho\.elan\bin;" + $env:PATH
cd C:\pal_exp\verify\spec\OurC
lake build                                  # -> .lake\build\bin\ourc_spec.exe
Get-Content input.txt | .\.lake\build\bin\ourc_spec.exe 3
```

`ourc_spec <1|2|3|4>` reads stdin (first line = test number, ignored) and writes the session
transcript exactly as the given project requires.  Exit codes: `0` normal; `3` the run reached
behaviour the documents leave **unspecified** (e.g. reading an uninitialized variable, division
by zero in P3/P4, an ill-typed operation, `cin` input, exceeding the step/depth/string resource
limits) — the transcript up to that point is printed and `UNSPECIFIED: <reason>` goes to stderr.
Such runs must not be used to judge an implementation beyond that point.

## Module map

| Module | Content | Main document sources |
|---|---|---|
| `OurC/Basic/Str.lean` | string helpers, code-point ordering (sorted listings) | – |
| `OurC/Basic/Num.lean` | 32-bit ints, exact decimal↔binary conversion, single-precision float constants, `%1.3f`, Java `Double.toString` | Proj1 p.4, p.11 |
| `OurC/Basic/Source.lean` | program text, first line skipping, line-based recovery | Proj1 p.2, p.5; Overview p.1 |
| `OurC/P1/Lexer.lean` | Project 1 tokens | Proj1 p.1, p.3–4, p.10 |
| `OurC/P1/Interp.lean` | Project 1 grammar, error priority, evaluation, REPL | Proj1 p.1–12 |
| `OurC/Lang/Lexer.lean` | Projects 2–4 tokens | Grammar p.1–2; Proj2 p.1 |
| `OurC/Lang/AST.lean` | abstract syntax | Grammar p.3–5 |
| `OurC/Lang/Parser.lean` | the EBNF as LL(1) recursive descent with interleaved undefined-identifier checks (static scoping) | Grammar p.3–5; Proj2 p.1; Proj4 p.1 (d) |
| `OurC/Lang/Messages.lean` | all message forms (P2 vs P3/P4 error format) | Proj2 p.1–8; Proj3/4 p.1 |
| `OurC/Lang/Pretty.lean` | `ListVariable` / `ListFunction` pretty printer | Proj2 p.6–9; Overview p.2 |
| `OurC/Lang/Value.lean` | values, type compatibility, coercion, operators, `cout` formatting | Proj3 p.1–3 |
| `OurC/Lang/Eval.lean` | expression/statement semantics, calls, by-ref/array parameters, system functions | Overview p.2–3; Proj3; Proj4 |
| `OurC/Lang/TopLevel.lean` | the session loop, relative line numbers, recovery, P2 vs P3/4 execution | Overview p.1–2; Proj2 p.2–9 |
| `Main.lean` | command line, exit codes | – |

Totality: lexers, formatting and number conversions are total (structural recursion / fuel =
text size).  Parsers are `partial` (mutual recursion consuming input).  Evaluation is `partial`
(while loops and P4 recursion are genuinely unbounded) and guarded by a step budget
(5·10^6), a call-depth limit (200) and a string-length limit (10^6) that are reported as
*unspecified*, never as OurC output.

## Coverage of the documents

* Proj1: whole grammar, quit rules, three error classes with priorities and detection points
  (p.9–10), line-skipping recovery, `Error` for division by zero, int/float arithmetic, tolerance
  comparisons, `%1.3f` output, type change of variables.
* Grammar: every token and every rule, all operators and precedence levels (incl. `& | ^`,
  `?:`, comma, compound assignments, prefix/postfix `++ --`, signs), definitions, formal
  parameters (`&`, arrays, `void`), compound statements with declarations, all statements.
* Proj2: syntax checking, undefined-identifier checking (scopes), definitions / redefinitions,
  system functions, pretty printing, error line numbers and recovery.
* Proj3: execution of all statements and operators, coercions, arrays, block-local variables,
  `cout` (incl. `cout << (cout << 5)`), comma and conditional expressions.
* Proj4: function calls, value / reference / array parameters, locals vs globals, return values,
  recursion.
* Explicitly *not* modelled (ignored part of Proj3 p.3–6): `InputBufferAppend`, `cin` input,
  run-time error messages; such runs are reported as unspecified.

Decisions on points the documents leave open are documented in the code next to the rule and
summarised in `TEACHER_DEVIATIONS.md` (section B).

## Validation

* `C:\pal_exp\verify\tools\diff_ourc.py` — (a) runs the spec on all OurC judge cases of
  `C:\pal_exp\verify\corpus\pal_cases.json`; (b) generates random programs per project with
  `tools\ourc_gen.py` (grammar-based; P3/P4 programs well-typed and initialised; lexical,
  syntactic and semantic error injection; comments and random line breaks) and compares the
  spec with the teacher jar.  Disagreements are saved (with a greedily reduced input) under
  `disagreements\`; teacher crashes under `disagreements\explained\`.
  `--with-deviations` lets the generator also produce the constructs of the known teacher
  defects; `--reduce P SEED --want CLASS` reduces one input.
* `tools\probe_cmp.py` — the hand-written black-box probes in `probes\` (teacher vs spec).
* `tools\corpus_ourc.py` — corpus only.

### Final agreement statistics

Run: `python diff_ourc.py --n 500 --size 25 --seed 11 --save-explained` (log: `final_run.log`;
each generated input holds ~25 user inputs plus their initialisation statements, i.e. typically
60–150 statements/definitions per input).

* Judge corpus (`pal_cases.json`, lang = OurC): **53 / 53 pass** (P1 14, P2 23, P3 11, P4 5).
* Generated inputs, spec vs teacher jar:

| Project | inputs | identical | explained (class) | unexplained |
|---|---|---|---|---|
| P1 | 500 | 382 (76.4 %) | 118 teacher rounding warnings (D-ROUND-TIE; all other lines identical, warned values rounded as in the spec) | 0 |
| P2 | 500 | 458 (91.6 %) | 42 `boolean` in ListVariable (D-LISTVAR-BOOLEAN; otherwise identical) | 0 |
| P3 | 500 | 423 (84.6 %) | 55 D-LISTVAR-BOOLEAN, 10 D-ROUND-TIE, 12 unspecified (generated error inputs that became valid but ill-typed statements; outputs identical up to that point) | 0 |
| P4 | 500 | 346 (69.2 %) | 90+5 D-P4-FUNC-REDEF (+boolean), 25 D-LISTVAR-BOOLEAN, 3 D-P4-INT-TO-FLOAT, 10 D-ROUND-TIE, 10 teacher crashes (array name without index inside an erroneous statement, top-level `return` remnant of a rejected function), 11 unspecified | 1 (`disagreements\P4_seed1140203`: int values ≥ 2^24 computed through float arithmetic; attributed to D-P4-INT-TO-FLOAT, which changes those values before they are truncated back to `int`) |

Taking the documented explanations into account the spec agrees with the teacher on 100 % of
the P1–P3 inputs and 499/500 P4 inputs.  An earlier run (`--seed 7`, 4×400 inputs) had one
further disagreement, `P2_seed720068`, which is D-P2-SIGN-PPMM (teacher P2 accepts `+ x ++`).
`--with-deviations` re-enables the constructs behind the remaining A-items of
`TEACHER_DEVIATIONS.md`; they then show up as disagreements (D-P1-ID-SEMI) or teacher
crashes (D-P3-DOWHILE, D-P4-LISTFUNC-CALL, D-P4-RECURSION) as expected.

## Known limitations

* The P2/P3/P4 line-number rule after an `if` without `else`, and after errors whose
  look-ahead token lies on a later line, follow the judge (the documents call it controversial).
* Floating-point formatting follows the decimal (shortest round-trip) value of the double; the
  teacher's own `%.3f` uses Java's older digit generator, which could differ in the last of 17
  significant digits for huge values (never observed).
* `Done()` exits when it is executed (P3/P4) or when it is a top-level statement (P2); the
  teacher's handling of `Done()` in other positions is erratic and unspecified by the documents.
* Behaviour outside the documents (see exit code 3) is deliberately not specified.
