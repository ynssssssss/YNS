# YNS benchmarks

## YNS 3.1 preview

These are development measurements on one Windows x64 machine (build 26300, AMD Family 23 Model 113). Other builds could overlap. Each row measures its own operation. No model was timed. The results cannot establish which language gets more real tasks right or needs fewer model tokens.

| Operation | Median YNS 3.1 | Comparison median | Raw samples |
|---|---:|---:|---|
| Saved edit and affected test, generated 101 files | 50.106 ms | — | [Scale](bench/scale.json) |
| Native HTTP service check | 1,800 ms | Cache disabled 7,511 ms | [Service](bench/apps.json) |
| Native expense tracker check | 1,724 ms | Cache disabled 9,669 ms | [Ledger](bench/apps.json) |
| New process checking 25,000 generated functions | 1,182 ms | Blood 3,853 ms | [Check](bench/large-check.json) |
| Three route tests after an edit | 42.8 ms evaluator | Blood 1,712 ms native | [Routes](bench/routes.json) |

### README figures

[Comparison samples](bench/comparison-31.json) come from YNS 3.1.0-preview.1 running [compare.ps1](bench/compare.ps1) on the Windows host above. The harness rotates execution order, discards three warmups and records 12 samples per tool. Figure 1 uses fresh checks of a one-line edit with 1,002 functions and a separate [seven-run Blood comparison](bench/large-check.json). Node checks syntax, MSVC uses /Zs and YNS runs its scalar checker. The persistent YNS session is excluded from the plot.

Figure 2 measures process startup, reading input, execution and writing the answer. The harness checks every answer against the expected result. C++ uses MSVC /O2, C# uses .NET Framework, JavaScript uses Node.js and YNS uses its native Windows build. Tool versions are in the sample file. Run `node bench/readme.cjs` to regenerate the plots from the published samples. Each panel starts at zero and uses its own time scale.

### What each script measures

- [Scale](bench/scale.cjs) generates 100,201 lines with 25,001 functions and 100 tests. The initial test request took 811 ms. Seven later requests changed a constant in one module. Each rechecked one declaration, reused 25,100, ran one affected test and skipped 99. The harness checked program output each time. Timing spans the JSONL request and response after saving the file. A separately timed search interleaved in 3.1 took 43.3 ms median. This synthetic project has independent module chains and low invalidation. A shared API change could cost much more.
- [Applications](bench/apps.ps1) edits a string in the actual [service](examples/service.yns) and [ledger](examples/expenses.yns). One warmup and five pairs of fresh full checks compare precompiled runtime headers enabled and disabled. Both translate the entire app and check test bodies. A deliberately invalid test must fail after warming the cache. These times exclude linking, launching and UI interactions.
- [Large check](bench/large-check.cjs) uses one generated file per language, matching arithmetic bodies in chains of 50 with language-specific entry points. The 3.26× time ratio compares the YNS scalar agent checker with Blood's offline package checker. Validation coverage and package overhead differ.
- [Routes](bench/routes.cjs) copies [the gateway's routing function and tests](examples/routes.yns), edits the path and expected request, and requires three passing tests from each tool. YNS evaluates the scalar code. Blood builds and runs native tests. This measures feedback latency for two workflows. It excludes sockets and does not measure HTTP throughput or native execution speed.

Both cross-language scripts use Blood 0.0.28 at `905363dd`, alternate tool order, discard one warmup and measure seven fresh processes per tool including startup and output. File writes are outside the timer. Disk caches may be warm. The large inputs are generated. No third-party production codebase was measured.

### Reproduce

Use the Windows setup in the README. The benchmark drivers use Node.js and PowerShell. For Blood, supply an absolute executable path and configure its native tools on PATH and SDK libraries in LIB.

```powershell
node bench/scale.cjs
.\bench\compare.ps1
.\bench\apps.ps1
node bench/large-check.cjs C:\tools\blood.exe
node bench/routes.cjs C:\tools\blood.exe
```

Results go into `build/`. Use `.\bench\apps.ps1 -Baseline bench/apps.json -MaxRatio 1.4` to fail if either cached median exceeds 140% of its baseline. Establish a local baseline first on different hardware.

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
