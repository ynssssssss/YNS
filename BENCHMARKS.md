# YNS benchmarks

## YNS 3.0 preview

The measurements below cover one Windows x64 machine. The scripts measure tool operations. They do not establish how quickly an AI model completes an application.

| Operation | YNS | Comparison | Samples |
|---|---:|---:|---|
| Check a changing budget CLI in a fresh process | 51.62 ms | Blood 0.0.28 took 224.01 ms | [11 per tool](bench/budget-results.json) |
| Rebuild an unchanged native ledger | 1,166.19 ms | Forced YNS recompilation took 16,546.16 ms | [3 per mode](bench/rebuild-results.json) |

[Budget check](bench/budget.cjs) changes the spending limit each round and uses identical arithmetic in both programs. Each tool starts a fresh process with its normal on-disk caches available. The script alternates order, discards three warmups and times successful checks including startup but excluding writes. YNS calls the scalar agent directly and includes two inline tests. Blood runs `check --offline` on a package with its own I/O and error handling. The tools validate different language features. No app generation, execution or test execution is timed. A separate manual run of the last edit (limit 10,013) returned identical output in both compiled programs for 1,500, 10,013 and 30,000 cents.

[Ledger rebuild](bench/rebuild.ps1) creates two copies of the same template and checks the executable output and file timestamp. After an initial build, it runs the cached build first in each pair and then forces compilation on the other copy. Translation, hashing and PowerShell startup count. The sample is small. Editing generated C++ requires a new native compilation.

```powershell
node bench/budget.cjs C:\path\to\blood.exe
.\bench\rebuild.ps1
```

### Five-request edit session

The [token harness](bench/tokens.cjs) also replaces the successful preview, reload and subsequent test with a single `apply`. The first failing preview is unchanged. The harness checks the revision, affected test, rejected seed and final state. On the small program, `o200k_base` counts 200 request and 295 response tokens, **495 total** versus 587 with seven compact requests and 1,002 with complete source. The corresponding `cl100k_base` totals are 488, 579 and 986. With 1,000 extra functions, `o200k_base` counts 15,499 versus 15,592 compact. The initial source dominates that workload. [Full counts](bench/tokens.json)

## Earlier YNS 2.0 preview measurements

[Raw samples and environment](bench/comparison.json) · [Harness](bench/compare.ps1) · [Comparison implementations](bench/other/)

All times are median wall-clock milliseconds. Lower is better. Each series had three warmups and 12 measured runs with rotating execution order. The machine ran Windows 10.0.26300.0 on AMD64 Family 23 Model 113 Stepping 0. Tool versions were MSVC 19.44.35230, .NET Framework csc 14.8.10001 and Node.js 24.21.0.

## Agent token usage

[Harness](bench/tokens.cjs) · [Recorded counts](bench/tokens.json)

Each run sends a complete unsaved file, tests it, requests context, previews a failing edit and a passing one, loads the passing edit, runs changed tests and advances state once. The baseline resends complete source for both previews and reload. The optimized client uses a revision-guarded patch for those three requests and asks for compact replies throughout. Both clients check outcomes including the failing seed, revision sequence and final state.

| Extra functions | Encoding | Full requests + replies | Compact requests + replies | Reduction |
|---:|---|---:|---:|---:|
| 0 | o200k_base | 491 + 511 | 243 + 344 | 41.4% |
| 0 | cl100k_base | 491 + 495 | 240 + 339 | 41.3% |
| 1,000 | o200k_base | 60,491 + 6,514 | 15,243 + 349 | 76.7% |
| 1,000 | cl100k_base | 60,491 + 6,498 | 15,240 + 344 | 76.7% |

The optional Node.js harness encodes each minified JSON line including its newline separately. It normalizes file paths and timing values. These deterministic counts exclude model prompts, reasoning, transport wrappers and billing. A client that already reads from disk or filters replies locally may see smaller savings. The session stores source text in memory and still scans the candidate when checking a patch.

After bootstrap, run from the repository root with Node.js and npm available.

```powershell
npm install --prefix build/token-tools --ignore-scripts --no-audit --no-fund js-tiktoken@1.0.21
node bench/tokens.cjs
```

## A one-function edit

Each round changes a constant in `inc`, called twice by `twice`. The larger file adds 1,000 unrelated functions. Source generation and disk writes are outside the timer.

| Functions | Fresh YNS agent | Fresh C++ MSVC | Fresh Node.js | YNS session |
|---:|---:|---:|---:|---:|
| 2 | 39.44 | 100.78 | 112.75 | 7.53 |
| 1,002 | 51.34 | 119.75 | 112.13 | 19.93 |

Fresh processes run `agent.exe check edit.yns --json`, `cl /nologo /std:c++17 /Zs edit.cpp` and `node --check edit.cjs` directly. Startup counts. No shell launcher is timed. YNS checks the supported scalar subset, MSVC checks header-free C++ and Node checks syntax only. On the larger file YNS used 57% less time than MSVC and 54% less than Node, calculated as `100 * (1 - YNS / baseline)`.

The session column measures a JSON request through pipes to an already running YNS process, including reading the file and receiving the response. It scans the file and rechecks only `inc` after the initial load. The harness checks that assertion. This took 61% less time than a fresh YNS check on the larger file. Process reuse and incremental checking both contribute. No competing language servers were measured.

## Running compiled programs and scripts

| Workload | Expected output | YNS native | C++ | C# (.NET Framework) | JavaScript (Node) |
|---|---:|---:|---:|---:|---:|
| [Fill and sum 8M values](bench/vectors.yns) | 1020000000 | 54.77 | 59.95 | 124.78 | 141.34 |
| [Recursive Fibonacci(36)](bench/recursion.yns) | 14930352 | 112.76 | 115.95 | 176.43 | 313.32 |
| [Count primes below 1M](bench/primes.yns) | 78498 | 423.79 | 430.33 | 482.55 | 505.07 |
| [Count commas in 500k rows](bench/text.yns) | 2000000 | 49.75 | 47.75 | 85.17 | 143.52 |

Each invocation starts a new process. The timer includes initialization, JIT where applicable, stdin and stdout. Compilation and input preparation are excluded. Every output must match the expected value, including warmups. Both native builds use MSVC with `/O2 /MT`. YNS uses the standard native backend. C# uses `/optimize+ /platform:x64`. The implementations use their own collection and I/O APIs.

For the vector program YNS took 56% less time than C# and 61% less than Node. C++ had the lowest median for text. Small differences between native programs may be noise. These short runs do not establish sustained throughput, performance on modern .NET, general language rankings or how quickly an AI solves a programming task.

## Reproduce

After [setup and bootstrap](README.md), use PowerShell 7 with Node.js on PATH and the Windows .NET Framework x64 compiler installed.

```powershell
.\bench\compare.ps1
(Get-Content .\build\comparison.json -Raw | ConvertFrom-Json).results | ForEach-Object { $_.name; $_.medianMs }
```

Use `.\bench\compare.ps1 -ChecksOnly` for edit checks alone. The output goes to `build/check-samples.json`. For the functional agent experiment, run `.\bench\proof.ps1` without Node.js. Its [recorded transcript](bench/agent-proof.json) omits local paths and timing noise.
