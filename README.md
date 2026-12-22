# Coding Agents versus a Semester-Long, Judge-Graded Interpreter Project

Artefacts of the study *"Can a Test Suite Still Assess Students? Coding Agents versus a Semester-Long,
Judge-Graded Interpreter Project"* (Jason Ho, Advantest).

The Programming Languages course of the Department of Information and Computer Engineering at Chung Yuan
Christian University (CYCU), Taiwan, asks students to implement two interpreters - OurC (a C subset) and
OurScheme (a Scheme subset) - in four stages each, graded by an online judge with 102 questions and 314 test
cases (35% hidden). We let three LLM coding agents solve both projects against the course's judge, with and
without the assignment text, three runs each, and verified every resulting program against executable formal
specifications written in Lean 4.

| | Spec + tests (ST) | Tests only (T) |
|---|---|---|
| O - Claude Opus 5.5 | 3/3 runs passed all 102 | 3/3 |
| G - GPT-6.2 Sol | 3/3 | 1/3 |
| D - DeepSeek-V4.1 Flash | 3/3 | 0/3 |

## Contents

| Folder | Content |
|---|---|
| [`assignment/`](assignment/) | The assignment documents of both projects, merged into one PDF with bookmarks |
| [`agent-programs/`](agent-programs/) | Final OurC and OurScheme programs of all 18 runs, as written by the agents |
| [`supplementary-tests/`](supplementary-tests/) | Counterexample tests that the official judge tests miss, in the judge's format |
| [`formal-verification/`](formal-verification/) | Lean 4 specifications, validation tools, and the differential-testing campaign |

Student data are not included. The instructor's reference implementation and the course judge are not
distributed.

## License

Code (specifications, scripts, tools) is released under the MIT License (`LICENSE`). Documents, test data and
the agent-generated programs are released under CC BY 4.0 (`LICENSE-CC-BY-4.0`). The assignment documents remain
the property of their authors and are included with the course staff's permission.

## Citation

```bibtex
@misc{ho2027testsuite,
  author = {Jason Ho},
  title  = {Can a Test Suite Still Assess Students? Coding Agents versus a Semester-Long, Judge-Graded Interpreter Project},
  year   = {2027},
  note   = {arXiv preprint}
}
```
