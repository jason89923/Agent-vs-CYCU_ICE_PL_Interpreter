# OurScheme – executable formal specification (Lean 4)

An executable specification of the OurScheme interpreter course assignment (Projects 1-4),
derived from the assignment documents (`experiment\docs\OurScheme\*.md`) and checked against
the judge answers and – as a black box only – the teacher's reference jars.

## Build and run

```powershell
$env:PATH = "C:\Users\jason-lc.ho\.elan\bin;$env:PATH"
cd C:\pal_exp\verify\spec\OurScheme
lake build                                   # -> .lake\build\bin\ourscheme_spec.exe
Get-Content input.txt | .\.lake\build\bin\ourscheme_spec.exe 3
```

`ourscheme_spec <project 1..4>` reads all of stdin (first line = test-case number, ignored)
and writes the complete interpreter output to stdout.  Project 1 = read + pretty print;
projects 2, 3 and 4 share one evaluator (the course uses one reference jar for all three,
and every later project only adds primitives).  CR-LF input is normalised to LF.

Differential testing (needs Python 3 and Java):

```powershell
python C:\pal_exp\verify\tools\diff_ourscheme.py                 # everything, defaults
python C:\pal_exp\verify\tools\diff_ourscheme.py --corpus-only   # fixed tests only
python C:\pal_exp\verify\tools\diff_ourscheme.py --n1 400 --n2 1000 --seed 1 --jobs 8
python C:\pal_exp\verify\tools\ourscheme_teacher.py 2 < prog.txt # run the teacher jar
```

The summary is written to `last_diff_report.txt`; every disagreement is stored in
`disagreements\` as `<name>.in`, `.spec.out`, `.teacher.out` (or `.judge.out`) and `.diff`
(random-input disagreements are additionally shrunk to `<name>_min.*`).

## Module map

| Module | Content | Main document sources |
|---|---|---|
| `OurScheme/Number.lean` | 32-bit INT arithmetic, correctly rounded decimal→binary64, Java `%.3f` formatting (exact shortest-digit + HALF_UP), near-half warning banner | Proj1 p.1-2, Proj2 p.16-18 |
| `OurScheme/Lexical.lean` | separators, tokens, INT/FLOAT/NIL/T/DOT/SYMBOL classification | HowTo p.1-2, Proj1 p.1-3, p.6 |
| `OurScheme/Value.lean` | S-expressions and run-time values (functions, ERROR objects, object identity) | Proj1 p.4-6, HowTo p.7, Proj4 p.1 |
| `OurScheme/Printer.lean` | pretty-print rules, `write` text | Proj1 p.19-21, Proj4 p.4-5, p.18 |
| `OurScheme/Reader.lean` | scanner + recursive-descent parser, the four syntax errors, error recovery, relative line/column numbering | HowTo p.2-3, Proj1 p.3, p.12-25, Proj4 p.15-18 |
| `OurScheme/Errors.lean` | every evaluation ERROR message form | HowTo p.3-6, Proj2 p.29-33, Proj3 p.3-15 |
| `OurScheme/Primitives.lean` | primitive table (names, arities, argument types), arithmetic, comparisons, `eqv?`/`equal?` | Proj2 p.3-6, Proj3 p.1-2, p.15, Proj4 p.1-7, HowTo p.8 |
| `OurScheme/Eval.lean` | environments, format rules of functional forms, `eval`/`apply` (fuel-bounded), semantics of every primitive | HowTo p.3-5, Proj2-Proj4 |
| `OurScheme/Repl.lean` | top-level loop for project 1 and 2-4, prompts, exit / EOF, test-number line | HowTo p.1, Proj1 p.1, p.14-22, Proj3 p.14-15 |
| `Main.lean` | command line, stdin/stdout | – |

Every rule carries a doc comment citing document and page (`Proj1 p.19` = OurSchemeProj1.md,
`## Page 19`; `HowTo` = HowToWriteOurScheme.md; `Intro` = OurSchemeIntro.md).

Totality: all functions are total.  Reader loops are bounded by the remaining input length;
the REPL by the input length; evaluation – genuinely unbounded – takes an explicit fuel
(`evalFuel = 400000` nested steps per top-level S-expression, ≈ recursion depth 50 000);
exhausting it yields `ERROR (evaluation too deep for the specification)`.

## Coverage of the documents

* **Project 1**: all tokens (incl. string escapes `\n \t \" \\` and the "ordinary backslash"
  rule), comments, DOT / `#t` / `#f` disambiguation, dotted pairs, quote, list printing rules,
  `%.3f` floats, the four syntax errors with relative Line/Column numbering, skipping the rest
  of the line after an error, several S-expressions per line, `(exit)`, EOF message.
* **Project 2**: `cons list quote define car cdr atom? pair? list? null? integer? real? number?
  string? boolean? symbol? + - * / not and or > >= < <= = string-append string>? string<?
  string=? eqv? equal? begin if cond clean-environment exit`, functions as values
  (`#<procedure car>`), the full error algorithm of HowTo p.3-5 (non-list, unbound symbol,
  attempt to apply non-function, incorrect number of arguments, incorrect argument type,
  division by zero, level of DEFINE/CLEAN-ENVIRONMENT/EXIT, DEFINE/COND format, no return value).
* **Project 3**: `define` of functions, `lambda`, `let`, LET/LAMBDA/SET! format errors,
  `unbound parameter` / `unbound test-condition` / `unbound condition` / `no return value`
  (Part II (a)-(f) incl. the DEFINE / CLEAN-ENVIRONMENT exception), `verbose`, `verbose?`.
* **Project 4**: `create-error-object error-object? read write display-string newline
  symbol->string number->string eval set!`, shared input stream for `read`
  (「哪個 input 字元是誰讀的？」), error objects returned by `read`.
* Not part of Projects 1-4 (Intro only): `set-car!`, `set-cdr!`, `write-line`, `read-line`,
  `load`, ... – unbound symbols, as in the reference implementation.

## Decisions where the documents are silent, ambiguous or contradictory (matched the teacher)

1. INT is 32-bit (wrap-around arithmetic, Java `int` division); an integer literal outside the
   32-bit range is read as a FLOAT.
2. FLOAT values whose fraction after the third decimal is within 0.002 of one half
   (`|frac(1000x) - 0.5| < 0.002`) print as
   `[[[[[============== ERROR-WARNING --------------- >>>>>>>x(%.6f)<<<<<< --------------- ERROR-WARNING ==============]]]]]`
   (the documents allow both C `printf` and Java `String.format`, which disagree there).
   Other floats: Java `String.format("%.3f")`.
3. "unexpected token" with a STRING token reports the column after the opening quote and the
   string content without quotes.
4. `read` errors use the same texts as the top level ("ERROR (no more input) : END-OF-FILE
   encountered", "ERROR (unexpected token) : ...", Proj4 p.15-16) – Proj4 p.2-3, p.14 also show
   older texts ("ERROR : END-OF-FILE encountered when there should be more input",
   "ERROR (unexpected character) : line 1 column 13 character 's'").
5. Nameless functions report `lambda` in "incorrect number of arguments" (also the judge
   answers), although HowTo p.4 / Proj3 p.7 write "lambda expression".
6. Format errors are `ERROR (DEFINE format) : <pretty printed S-exp>` (also COND, SET!, LET,
   LAMBDA); "no return value" (not the Intro's "no return result").  `(let () body)` is legal
   (Proj3: zero or more pairs; HowTo p.8 says one or more).
7. No closures: a function body sees its parameters and the global environment only; `let`
   bodies additionally see the enclosing local frames.  (Intro p.9's `let`/`lambda` example
   printing 45 is inconsistent with its own static-scoping section; the teacher answers
   `ERROR (unbound symbol) : bar`.)  `set!` assigns the innermost visible binding, else global.
8. `eval` evaluates in the global environment and at the *top level* (so `define`,
   `clean-environment`, `exit` are allowed inside it); level errors and functional-form dispatch
   are decided by the operator symbol as written (`(define myexit exit) (begin (myexit))` exits).
9. `(eqv? 1 1.0)` and `(equal? 1 1.0)` are `#t` (numbers compared by value); ERROR objects
   count as strings for `string?`, `string-append`, string comparisons and `equal?`.
10. Argument evaluation, type check and the division-by-zero check proceed argument by
    argument (`(/ 1 0 "a")` → division by zero; `(+ "a" undefined)` → type error).
11. Duplicate parameters / `let` variables are allowed; the last binding wins.

Documented teacher deviations (spec follows the documents) are in `TEACHER_DEVIATIONS.md`:
D1 Java-style number tokens (`++1`, `1e5`, `1d`, `Infinity` …), D2 primitive names as `define`
parameters, D3 `number->string` via 32-bit float, D4-D6 teacher crashes (symbol vs nil/#t/function
equality, functional forms called through another name, Java stack overflow at depth ≈ 1000).

## Known limitations

* Java's `Formatter` derives digits with `FloatingDecimal`; the spec uses the shortest
  round-trip decimal (ties to even).  They agreed on all 20 000 random samples, but rare
  doubles where the old JDK algorithm is not shortest could print differently.
* Calling a functional form through another name (`(define myif if)`) is not defined by the
  documents; the spec evaluates the operands and reports `ERROR : <operator>`.
* Input is decoded as UTF-8 and columns count Unicode characters; only ASCII was tested.
* Evaluation depth is limited by the fuel (far beyond the teacher's own limit).

## Final agreement statistics

Seed 20261222, `--n1 400 --n2 1000` (see `last_diff_report.txt`):

```
corpus: 22/22 OurScheme judge cases pass
probes: 22/22 hand-written probe inputs agree with the teacher
documented deviations: 7/7 illustration inputs differ from the teacher (expected: all)
float printing: 20000/20000 random FLOAT literals printed exactly as Java Double.parseDouble + String.format (+ banner rule)
project 1 (OurSchemeProj1.jar): 400/400 generated inputs agree exactly (100.0%); per-prompt agreement 10222/10222 (100.00%); teacher crashed on 0 input(s) (excluded)
projects 2-4 (OurSchemeProj2_4.jar): 1101/1101 generated inputs agree exactly (100.0%); per-prompt agreement 34105/34105 (100.00%); teacher crashed on 32 input(s) (excluded)
  teacher crash x18: Exception in thread "main" java.lang.Exception: atom-type of first argument >>21<< is neither SYS_CONSTANT, SYS_PROCEDURE, nor USR_PROCEDURE
  teacher crash x14: Exception in thread "main" java.lang.Exception: atom-type of second argument >>21<< is neither SYS_CONSTANT, SYS_PROCEDURE, nor USR_PROCEDURE
inputs on which the teacher crashed and the spec disagrees before the crash: 0
disagreements saved: 0 (directory C:\pal_exp\verify\spec\OurScheme\disagreements)
```

The 32 excluded inputs are those on which the teacher crashed (all D4 in this run); on all of
them the spec agrees with every prompt the teacher completed before crashing.  The only
differences between spec and teacher found anywhere are the documented deviations D1-D6.
(The `disagreements\` directory then contains only the `deviation_*` illustrations.)
