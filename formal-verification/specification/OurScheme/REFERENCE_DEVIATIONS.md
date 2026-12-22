# Teacher deviations

The reference implementation (teacher jars `OurSchemeProj1.jar`, `OurSchemeProj2_4.jar`, used
only as a black box) differs from the assignment documents in the cases below.  Following the
rules of the experiment, the specification keeps the **document** semantics only where the
documents are unambiguous; everywhere else it matches the teacher (those "ambiguous, matched
teacher" decisions are listed in README.md).

Each entry has an illustration input under `tests/deviations/`; `diff_ourscheme.py` runs them and
stores spec/teacher outputs as `disagreements/deviation_*`.

## D1 – Number tokens accepted by Java's number parsers (both jars)

Documents (OurSchemeProj1.md p.1-2, HowToWriteOurScheme.md p.1):

> INT // e.g., '123', '+123', '-123'
> FLOAT // '123.567', '123.', '.567', '+123.4', '-.123'
> SYMBOL // a consecutive sequence of printable characters that are not numbers, ...

Teacher: reads `++1` as the INT 1, and `1e5`, `1E5`, `.5e1`, `1d`, `1.5f`, `+Infinity`, `NaN`,
`Infinity` as FLOATs (`(number? '1d)` → `#t`).

Spec: INT = `[+-]?digit+`, FLOAT = `[+-]?(digit+ . digit* | . digit+)`; everything else is a
SYMBOL.  **Evidence that the judge agrees with the documents:** judge case Proj1 Q7/Q9
(`pal_cases.json`), input `(++1)`, expected answer `( ++1 )`; the teacher jar prints `( 1 )`
(these are the only two judge cases the teacher jar fails).

```
> ++1            teacher: 1          spec: ++1
> 1e5            teacher: 100000.000 spec: 1e5
> (number? '1d)  teacher: #t         spec: nil
```

## D2 – Primitive names as `define` parameters (Proj2_4 jar)

HowToWriteOurScheme.md p.8: "Below, the word 'symbol' should be taken to mean : a symbol that
is not a primitive symbol ... 'define' expects that either its first argument is a symbol or
its first argument is a list of one or more symbols."  HowTo p.3: `(define ( one-or-more-symbols )
one-or-more-S-expressions )`.

Teacher accepts primitive names as parameters (`(define (f car) car)` → `f defined`, `(f 3)` →
`#<procedure car>`), although it rejects them for `lambda` (`(lambda (car) 1)` →
`ERROR (LAMBDA format)`) and `let`.

Spec: `ERROR (DEFINE format) : ( define ( f car ) car )` (pretty printed).

## D3 – `number->string` narrows FLOATs to 32-bit floats (Proj2_4 jar)

OurSchemeProj4.md p.4: "'number->string' accepts a number and returns an S-expression that is
this number "in string format." ... (If the number is not an integer, then just use
printf( "%.3f", ...) of String.format( "%.3f", ...) to get the string form of it)."

Teacher: `(number->string 1234567.891)` → `"1234567.875"`, `(number->string 16777217.0)` →
`"16777216.000"` (the value of the float `(float) x`), while printing the same numbers directly
gives `1234567.891` and `16777217.000`.

Spec: `"1234567.891"`, `"16777217.000"` (the same text as printing the number).

## D4 – Crash in `eqv?` / `equal?` (Proj2_4 jar)

OurSchemeIntro.md p.6, OurSchemeProj2.md p.20: "eqv? returns "true" only when the two being
compared objects are atoms (except in the case of strings) ... or when the two being compared
objects occupy the same memory space"; `equal?` "corresponds the usual notion of equality".

Teacher: comparing a symbol with `nil`, `#t` or a function (e.g. `(equal? 'a nil)`,
`(eqv? #t 'a)`, `(equal? car 'a)`) aborts the interpreter with
`java.lang.Exception: atom-type of first argument >>21<< is neither SYS_CONSTANT, SYS_PROCEDURE,
nor USR_PROCEDURE`.  Spec: `nil`.  (Generated inputs on which the teacher crashes are excluded
from the agreement statistics; the outputs before the crash are still compared.)

## D5 – Crash when a functional form is called through another name (Proj2_4 jar)

The documents do not define `(define mylam lambda) ((mylam (x) x) 3)` / `(myif #t 1 2)`; HowTo
p.3 dispatches functional forms on the *symbol* ("if SYM is 'define' or 'set!' ...") and treats
any other known function name as a function whose arguments are evaluated.  For applications
the documents do not cover, HowTo p.5 ("error message 之「其他」") prescribes `ERROR : aaa`.

Teacher: evaluates the operands like function arguments (`(mydef x 1)` →
`ERROR (unbound symbol) : x`, same as the spec) and then aborts with
`java.lang.Exception: Should not be called.`  Spec: `ERROR : myif`.

## D6 – Java stack overflow on moderately deep recursion (Proj2_4 jar)

Nothing in the documents limits recursion depth.  The teacher dies with
`java.lang.StackOverflowError` already for a non-tail recursion of depth ~1000
(`(define (g n) (if (= n 0) 0 (+ 1 (g (- n 1))))) (g 1000)`).  The spec evaluates such programs
(its own limit is an explicit fuel of 400 000 nested evaluation steps, roughly depth 50 000,
reported as `ERROR (evaluation too deep for the specification)`).
