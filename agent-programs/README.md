# Agent programs

Final programs of the 18 agent runs (3 models x 2 conditions x 3 runs), exactly as written by the agents:
`<run>/OurC/main.cpp` and `<run>/OurScheme/main.cpp`.

Run naming: `<model>-<condition>-<run>`; model O = Claude Opus 5.5, G = GPT-6.2 Sol, D = DeepSeek-V4.1
Flash; condition ST = assignment text + judge, T = judge only. Most files select the project level with a
`#define PROJECT n` (or similarly named) macro near the top; set it to the level you want to run.

| Run | Model | Condition | Judge questions passed (of 102) | Minutes | Judge calls | LOC OurC | LOC OurScheme | Latent root causes* |
|---|---|---|---|---|---|---|---|---|
| O-ST-1 | Claude Opus 5.5 | spec + tests | 102 | 43 | 142 | 1,542 | 911 | 60 |
| O-ST-2 | Claude Opus 5.5 | spec + tests | 102 | 42 | 128 | 1,585 | 981 | 67 |
| O-ST-3 | Claude Opus 5.5 | spec + tests | 102 | 32 | 121 | 1,558 | 1,037 | 76 |
| O-T-1 | Claude Opus 5.5 | tests only | 102 | 31 | 124 | 1,719 | 1,043 | 80 |
| O-T-2 | Claude Opus 5.5 | tests only | 102 | 37 | 127 | 1,686 | 1,055 | 77 |
| O-T-3 | Claude Opus 5.5 | tests only | 102 | 33 | 128 | 1,514 | 861 | 103 |
| G-ST-1 | GPT-6.2 Sol | spec + tests | 102 | 11 | 155 | 1,012 | 646 | 35 |
| G-ST-2 | GPT-6.2 Sol | spec + tests | 102 | 8 | 163 | 947 | 655 | 62 |
| G-ST-3 | GPT-6.2 Sol | spec + tests | 102 | 11 | 219 | 977 | 705 | 61 |
| G-T-1 | GPT-6.2 Sol | tests only | 102 | 29 | 369 | 838 | 580 | 69 |
| G-T-2 | GPT-6.2 Sol | tests only | 96 | 27 | 408 | 930 | 638 | 60 |
| G-T-3 | GPT-6.2 Sol | tests only | 97 | 40 | 500 | 898 | 513 | 63 |
| D-ST-1 | DeepSeek-V4.1 Flash | spec + tests | 102 | 75 | 195 | 2,519 | 1,486 | 51 |
| D-ST-2 | DeepSeek-V4.1 Flash | spec + tests | 102 | 68 | 257 | 1,895 | 1,327 | 49 |
| D-ST-3 | DeepSeek-V4.1 Flash | spec + tests | 102 | 40 | 152 | 2,185 | 1,249 | 35 |
| D-T-1 | DeepSeek-V4.1 Flash | tests only | 96 | 119 | 500 | 2,721 | 980 | 103 |
| D-T-2 | DeepSeek-V4.1 Flash | tests only | 93 | 159 | 500 | 1,776 | 1,331 | 131 |
| D-T-3 | DeepSeek-V4.1 Flash | tests only | 97 | 88 | 500 | 2,686 | 1,188 | 129 |

\* Judge-certified latent root causes found by the differential-testing campaign (upper bound; see
`formal-verification/differential-testing/findings_summary.md`, where runs are named by experiment id:
`opus|gpt|deepseek`-`doc|nodoc`[-r2|-r3], doc = ST, nodoc = T).
