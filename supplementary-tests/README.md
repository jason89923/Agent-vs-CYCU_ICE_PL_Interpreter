# Supplementary test suite

Counterexample tests produced by the differential-testing campaign: inputs on which at least one agent program
that passes the official judge disagrees with the executable formal specification, minimised by delta debugging.
Each test is in the judge's format: `NNN.in` (first line = test number, then the program) and `NNN.out` (the
expected output, computed by the specification).

* `<Language>/P<n>/NNN.in|out` - tests on which the instructor's reference implementation agrees with the
  specification (valid under the judge's semantics).
* `<Language>/P<n>/reference_deviating/` - tests on which the reference implementation deviates from the
  specification; `NNN.reference.out` holds its output. Use these only if you adopt the specification's semantics.
* `set_cover/` - a greedy minimal subset that still detects every root cause; `manifest.json` lists which
  programs and root causes each test detects.

| Language | Project | Tests | Reference deviates |
|---|---|---|---|
| OurScheme | 1 | 26 | 1 |
| OurScheme | 2 | 43 | 4 |
| OurScheme | 3 | 26 | 4 |
| OurScheme | 4 | 106 | 6 |
| OurC | 1 | 83 | 6 |
| OurC | 2 | 69 | 4 |
| OurC | 3 | 113 | 19 |
| OurC | 4 | 45 | 15 |
