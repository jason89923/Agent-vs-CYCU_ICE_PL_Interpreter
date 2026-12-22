# Teacher (reference jar) deviations from the OurC documents

The teacher jars (`reference\OurCProject{1..4}.jar`) were used **only as black boxes**.  Every item
below was reproduced with a small input; the inputs live in `probes\` (run
`python C:\pal_exp\verify\tools\probe_cmp.py <glob>` to see teacher vs. spec side by side).

Rule applied: if the documents are unambiguous, the spec keeps the document semantics and the
item is listed in section A.  Where the documents are silent or ambiguous the spec follows the
teacher (section B, listed for transparency).  Section C lists teacher crashes/hangs on inputs
whose behaviour the documents leave unspecified (the spec reports `UNSPECIFIED`, exit code 3, or
does something reasonable; these are not counted as disagreements).

The differential tester (`tools\diff_ourc.py`) recognises the A-items it can (`D-P4-FUNC-REDEF`,
`D-LISTVAR-BOOLEAN` by output transformation, `D-P4-INT-TO-FLOAT` by numeric comparison,
`teacher-warning` for D-ROUND-TIE) and its generator avoids most of the others
(D-P1-ID-SEMI, D-P3-DOWHILE, D-P4-ARG-EXPR, D-P4-LISTFUNC-CALL, recursion, return in loops)
unless `--with-deviations` is given.

## A. Teacher deviates, documents are unambiguous — spec keeps the documents

### D-P1-ID-SEMI — Project 1 command `ID ;`
* Doc: OurC-Proj1 p.9, Case 2(a): if the token after the first identifier is grammatical
  (`;` is), "此 token(即 ID) 必須被 define 過"; the value of the command is the value of the
  expression (p.11 `> a;` → `5`).
* Teacher: does not look the identifier up; prints the *previous* result (or
  `System error - main() No. 1 : invalid answer type -1`).
* Example (`probes\p1f.txt`): `a := 1; b := 2; a;` → teacher `2`, spec `1`;
  `c;` (undefined) → teacher prints the last value, spec `Undefined identifier : 'c'`.

### D-P1-DIV0 — division by zero in Project 1
* Doc: OurC-Proj1 p.3: "there may be errors that are neither ... (e.g., division by zero), your
  program should just output 'Error'" (example `> 3/0` → `Error`).
* Teacher: `3/0;` and `0/0;` crash the program (output ends); `3.0/0;` prints `Infinity`.
* Spec: prints `Error` (the rest of that line is discarded, p.10 item 4).

### D-ROUND-TIE — float output exactly half-way at the 4th decimal (P1, P3, P4)
* Doc: OurC-Proj1 p.11 item 5: `31.0625;` → `31.063`, `31.03125;` → `31.031`.
* Teacher: prints `[[[[[============== ERROR-WARNING --------------- >>>>>>>31.062500<<<<<< ...`
  whenever the value printed with 6 decimals ends in `500`.
* Spec: rounds the decimal value half-up (`31.063`).  The tester classifies these runs as
  `teacher-warning`.

### D-P4-FUNC-REDEF — message for a redefined function (Project 4 only)
* Doc: OurC-Proj2 p.8 (the OurC system description shared by Projects 2–4):
  `New definition of InputSalary() entered ...`.  Projects 2 and 3 of the teacher do this.
* Teacher P4: prints `Definition of F() entered ...` again (variables still get `New definition`).
* Example (`probes\p4e.txt`): `void F() { int x ; }` twice.

### D-LISTVAR-BOOLEAN — `ListVariable` of a `bool` variable (P2, P3, P4)
* Doc: OurC-Proj2 p.1 "ListVariable(char name[]); // the definition of a particular variable";
  the reserved word is `bool` (Grammar p.1); examples `char chArray[ 30 ] ;`, `float hello ;`.
* Teacher: prints `boolean b ;` / `boolean c[ 3 ] ;` (but `ListFunction` prints `bool`).
* Example: `probes\p2i.txt`.

### D-P2-PARAM-LEAK — parameters of a rejected function stay visible (P2–P4)
* Doc: OurC-Proj234-Overview p.1: "when an error occurs, the current user input is discarded";
  the parameters belong to the discarded definition.
* Teacher: after an error inside a function body, the *parameters* of that function remain
  declared for the following inputs (locals do not).
* Example (`probes\p2h.txt`): `void F( int p0 ) { int loc ; p0 = $ ;` then `p0 = 1 ;` →
  teacher `Statement executed ...`, spec `Line 1 : undefined identifier : 'p0'`.

### D-P4-ARG-EXPR — value of an argument expression (Project 4)
* Doc: Grammar p.3–4 `actual_parameter_list : basic_expression { ',' basic_expression }`;
  a by-value parameter receives the value of the argument expression.
* Teacher: when the argument starts with an identifier or with `( expression )` and continues
  with binary operators, only the leading operand is passed: with `i = 32`, `G( i - 2 )` passes
  `32`, `G( c[0] * 2 )` → `32`, `G( ( 1 ) + i )` → `1`, `G( f + 1 )` → `f`; `G( 3 + i * 2 )`,
  `G( -i + 1 )`, `G( i > 3 ? 7 : 8 )` are correct (`probes\p4g.txt`, `probes\p4h.txt`).

### D-P4-RETURN-IN-LOOP — `return` inside a `while` body (Project 4)
* Doc: Grammar p.3: `statement : ... | RETURN [ expression ] ';' | WHILE '(' expression ')'
  statement` — a return statement may be the (part of the) loop body.
* Teacher: executing such a return prints `Line 1 : unexpected token 'return'` and abandons the
  statement (`probes\p4b.txt`: `int C( int n ) { while ( n > 0 ) { return n ; } return 0 ; }`).

### D-P4-LISTFUNC-CALL — calling a function after `ListFunction` of it (Project 4)
* Doc: Proj2 p.1 / Overview p.2: ListFunction just prints the definition.
* Teacher: any later call of that function crashes the interpreter (`probes\p4n.txt`).

### D-P3-DOWHILE — do-while in Project 3
* Doc: Grammar p.3 `DO statement WHILE '(' expression ')' ';'` (Proj3 p.1: everything except
  function calls is in scope).
* Teacher P3: the loop body runs, then the interpreter crashes (`probes\p3m.txt`).
  (Teacher P4 is correct.)

### D-P4-RECURSION — recursive functions (Project 4)
* Doc: nothing forbids recursion (Grammar p.3; Proj4 p.1–2).  The teacher P4 accepts the
  definition (`Definition of Fact() entered ...`) but crashes when the call is executed.
  The spec executes recursion (with a depth limit reported as unspecified).

### D-P2-SIGN-PPMM — `- x ++` accepted by the Project 2 teacher
* Doc: Grammar p.1: "如果有 sign 出現於 ID 或 ID'[' expression ']'之前、就不可以有 PP/MM 出現於同一
  ID 或 ID'['expression ']'的前或後"; Grammar p.5 `signed_unary_exp` has no PP/MM.
* Teacher P2: `y = - x ++ ;` → `Statement executed ...`; spec (and teacher P3/P4):
  `Line 1 : unexpected token : '++'` (`probes\p2j.txt`).

### D-P4-INT-TO-FLOAT — int operand promoted to float through single precision (Project 4)
* Doc: Proj4 p.1: "Proj.3 該有的功能也都在測試範圍內" — Project 4 must keep the Project 3
  semantics.  Teacher P3 (and P1) promote `int` operands exactly.
* Teacher P4: in mixed arithmetic the int operand is first rounded to single precision:
  `int w ; w = 285945882 ; cout << w + 1.0 ;` → P4 `285945889.000`, P3 `285945883.000`
  (`probes\p4p.txt`, `probes\p4q.txt`, `probes\p3s.txt`).  Visible only for |int| ≥ 2^24.
  The tester recognises outputs that differ only in such large numbers (relative difference
  < 10^-6) as this deviation.

## B. Documents silent or ambiguous — spec follows the teacher (= the PAL judge)

| Topic | Teacher / spec behaviour | Document situation |
|---|---|---|
| P1 `int / int` | truncating integer division (`7/2` → `3`) | p.11 item 6 only covers int-float; the p.6 example 二 (`(1/100) = (1/1000000)` → `false`) contradicts the p.4 version that uses `1.0`; ambiguous |
| P1 tolerance | `=`: \|a−b\| ≤ 0.0001; `<>` its negation; `a > b`: a−b > 0.0001; `a < b`: b−a > 0.0001; `>=`/`<=` exact | p.4 gives only `=` and `>` examples |
| float constants | rounded to single precision, arithmetic in double (`16777217.0;` → `16777216.000`; `3 = 3.00010001;` → `true`) | precision not specified (type is called `float`) |
| `%.3f` digits | rounds the shortest decimal representation (very large values show 17 significant digits then zeros) | "something like printf" |
| P3/P4 `cout << float` | `%.3f` followed by a line break (`cout << 1.5 ;` → `1.500\n`) | no P3 float output format given |
| float in string `+` | Java `Double.toString` (`"a" + 1.0/3` → `a0.3333333333333333`, `1.0E8`) | only "string is compatible with any type" |
| `&&`, `\|\|` | both operands are always evaluated | silent |
| postfix at the start of a basic expression | `j = i++ + ++i` (i=1) gives j=3, i=3: the increment is applied after the rest of that basic expression | silent (undefined in C) |
| value parameters / return values | parameter takes the argument's type, no conversion on return (`float FF(float x){return x/2;}` `FF(3)` → `1`) | Proj4 p.1 (a): no checking |
| P3/P4 error message format | `Line 1 : unexpected token ';'` (no colon before the quoted item) | documents show the colon; the judge answers (Proj3 Q15/16) do not |
| function's own name in its body | undefined in P2/P3, visible in P4 | silent |
| comparisons in P3/P4 | exact (no 0.0001 tolerance) | tolerance is stated for Proj1 only |
| line number after `if` without `else` | the token that ended the `if` is on line 1 of the next input | Proj2 p.9 calls this controversial |

## C. Teacher failures on unspecified inputs (informational)

All of these are outside the documents ("test data ... guaranteed compatible", Proj3 p.1; no
`cin`, Proj3 p.2; etc.).  The spec reports `UNSPECIFIED: <reason>` (exit code 3).

* reading an uninitialized variable: teacher yields `-99999` (int), `-7777.700` (float), `' '`,
  `false`, `null` (string);
* `x = 5 / 0`, `% 0`: crash; `5.0 / 0`: `Infinity`;
* integer literal ≥ 2^31: crash (P1, P3);
* string variable assigned an int/float/bool, `==` on bool/char/string, `&` `|` `^`: crash or
  odd results (`"abc" == "abc"` yields `abc`);
* array name used without index (`z ;`, `z ? 1 : 2 ;`): P4 crash, even inside a statement with a
  syntax error;
* unterminated string constant (`x = "abc` + newline): the teacher hangs; the spec reports
  `unrecognized token with first char '"'`;
* top-level `return expr ;` in P4: crash (P3: `Statement executed ...`, as in the spec);
* `Done()` anywhere but as a top-level statement: erratic (exits even when inside a false `if` or
  a function definition; `cout << Done()` reports `undefined identifier 'Done'`);
* `cin >> x`: no input mechanism (InputBufferAppend is in the ignored part of Proj3 p.3); teacher
  leaves `x` unchanged;
* non-void function ending without `return` used as a value: crash.
