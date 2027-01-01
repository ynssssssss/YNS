![YNS 3.1 Preview. The five-request demo used 495 tool-message tokens.](docs/yns.svg)

[Quick start](#try-it-on-windows-x64) · [Agent protocol](AGENTS.md) · [Examples](examples/) · [Benchmarks](BENCHMARKS.md) · [MIT license](LICENSE)

# YNS 3.1 Preview

YNS gives coding agents a way to ask **what would break if I changed this function?** An agent can inspect callers, try an unsaved edit and run the tests that depend on it. The running program keeps its current state while the agent experiments.

[New in 3.1](docs/3.1.md) · Search a project within a byte budget, preview a multi-file rename, merge tested proposals and restore an editing session. Native apps gain range types, JSON serialization, capability checks and configurable Windows forms.

![Median edit and affected test time on a generated 101-file scalar project fell from 765 ms to 50 ms.](docs/scale.svg)

The warm edit took **93% less time** on this generated workload. On two complete example apps, reusing runtime headers cut median native check time by **76% for the HTTP service** and **82% for the SQLite ledger**. [Methods, raw samples and cross-language checks](BENCHMARKS.md)

## Build a desktop app

From a checkout on Windows x64, run this in PowerShell 7. The [installer](install.ps1) downloads the local Microsoft toolchain and builds YNS. Use a new project name and a trusted working directory.

```powershell
.\install.ps1
.\yns.cmd init ledger expenses
$report = .\yns.cmd verify ledger/main.yns --json | ConvertFrom-Json
if (!$report.ok) { throw ($report | ConvertTo-Json -Depth 6) }
Push-Location ledger
try { & $report.path } finally { Pop-Location }
```

The [expense tracker](examples/expenses.yns) stores whole cents in SQLite, draws a category chart and exports CSV. It also runs as a CLI or read-only loopback service. [App walkthrough and target support](docs/apps.md) · [Coding agent skill](skills/yns/SKILL.md)

Use the full Windows compiler for this app. The compact session below works on scalar programs such as [budget.yns](examples/budget.yns). Native desktop processes cannot hot-swap code in this preview.

**Try this prompt with a coding agent**

> Read skills/yns/SKILL.md. Create a new expenses project. Add a test for a category longer than 30 characters. Run verify and demonstrate CSV export in a temporary folder.

## Send the change once

With `examples/live.yns` loaded at revision 1, an agent can try a one-line edit without resending the program.

```json
{"op":"preview","revision":1,"patch":{"from":"n + 1","to":"n + 3"},"compact":true}
```

With `op` set to `apply`, YNS tests the change and accepts it into the session only if tests run and pass. The five-request demo used **495 tokens** including the initial source, a failed preview and the final state check.

In a seven-request session, patches and compact replies reduced JSON traffic from **1,002 to 587 tokens** on this example and **67,005 to 15,592 tokens** with 1,000 extra functions. Both runs included the initial source. These counts use `o200k_base` and cover only the tool messages. [Reproduce the comparison](BENCHMARKS.md#agent-token-usage) · [Use patches](AGENTS.md#compact-edits)

## Try a change before committing it

After [setup](#try-it-on-windows-x64), run this from PowerShell. It loads [live.yns](examples/live.yns), finds the tests that depend on `delta` and tries replacing `n + 1` with `n + 0`.

```powershell
$file = 'examples/live.yns'
$edit = (Get-Content $file -Raw).Replace('n + 1', 'n + 0')
@(
    @{op='test'; file=$file}
    @{op='context'; name='delta'}
    @{op='preview'; file=$file; source=$edit}
    @{op='tick'}
) | ForEach-Object { $_ | ConvertTo-Json -Compress } | .\yns.cmd serve
```

The agent sees that `step` calls `delta` and that the test `step increases` depends on it. The preview fails at seed **0**, skips the unrelated square test and leaves the file untouched. The final `tick` returns **1** using the original function. [View the four replies](docs/preview.json) with paths shortened and timings removed.

**Give your coding agent this prompt**

> Read AGENTS.md and inspect examples/live.yns. Use one YNS session to test the original, inspect delta and preview a change to n + 3. Report the affected tests and revision. Leave the source unchanged.

## What an agent can verify

The [eight-step transcript](bench/agent-proof.json) records requests and responses for [this program](examples/live.yns). The [replay script](bench/proof.ps1) checks the results and fails if the expected behavior changes.

| Agent task | Observed result | Why it helps |
|---|---|---|
| Change `delta` from `n + 1` to `n + 3` | Reused five of six declarations. Ran one of two tests. | The agent can see which code it affected, including indirect callers. |
| Introduce `delat` | Received a source location, expected token and replacement `delta`. | The client verified the old text, applied the edit and checked the result without parsing an error string. |
| Keep running after a failed edit | The next `tick` used the last valid revision and advanced state from 1 to 4. | A rejected change leaves a working version available. |
| Debug a failing property | Reduced a failing seed from 101 to 9 and replayed it. | The agent can reproduce the failure with a small input. |

These are scripted checks of compiler behavior. Model accuracy, token savings and time to complete real tasks remain unmeasured.

## Try it on Windows x64

From the repository root in PowerShell 7, run the following commands. Setup downloads the pinned Microsoft C++ tools and Windows SDK into `.tools`. Bootstrap uses those tools to build the compiler and agent engine.

```powershell
.\install.ps1
.\yns.cmd check examples/live.yns --json
.\yns.cmd test examples/live.yns --changed --json
.\yns.cmd run examples/live.yns
```

The program prints `42`. Its functions and tests share a source file.

```yns
fn delta(n: u64) -> u64 { n + 1 }
fn step(state: u64) -> u64 { delta(state) }
fn square(n: u64) -> u64 { n * n }

fn main() { print(step(41)) }

test "step increases" (seed: u64) { assert step(seed) > seed }
test "square" { assert square(6) == 36 }
```

Send two JSON lines to the same session, then reproduce the complete experiment.

```powershell
@('{"op":"check","file":"examples/live.yns"}','{"op":"tick"}') | .\yns.cmd serve
.\bench\proof.ps1 -Output "$PWD\build\agent-proof.json"
```

## How fast is it?

The Windows ledger rebuilt in **1.17 s** with an unchanged binary versus **16.55 s** with recompilation forced. On a separate small budget CLI, the YNS agent checked an edit in **51.62 ms** versus **224.01 ms** for Blood 0.0.28. Both checks started fresh processes. Scope and validation differ. [Methods, versions and samples](BENCHMARKS.md#yns-30-preview)

### Earlier 2.0 preview measurements

![Fresh checks took 51.34 ms for YNS, 119.75 ms for MSVC and 112.13 ms for Node.](docs/checks.svg)

A running YNS session checked the same edit in **19.93 ms**. It rechecked one function and reused 1,001. The chart above starts a new process for each check. [Inspect all samples](bench/comparison.json).

![YNS had the lowest median for vectors, recursion and primes. C++ had the lowest for text.](docs/runtime.svg)


- **Checking a file from a fresh process** took 51.34 ms for 1,002 functions, 57% less time than MSVC C++ and 54% less than Node's JavaScript syntax check. Each tool checks different language rules.
- **Filling and summing 8 million values** took 54.77 ms with native YNS, 59.95 ms with C++, 124.78 ms with C# on .NET Framework and 141.34 ms with Node.js. C++ finished the text workload sooner than YNS.

These are medians of 12 runs on one Windows machine. Startup is included. [All workloads, tool versions, limitations and reproduction steps](BENCHMARKS.md).

## What ships in this preview

The [compiler frontend](bootstrap/seed.yns) is written in YNS. The full native build uses C++ and MSVC. It supports features such as records, collections, channels, JSON and HTTP. The separate [agent engine](agent/) supports a smaller set of programs. Its experimental `direct` command emits a Windows x64 executable without invoking a C++ compiler after bootstrap. Live updates currently preserve one unsigned integer in the session interpreter.

The native Windows workflow needs neither Node.js nor Clang. Optional WASI builds use Clang. The token and comparison scripts use Node.js. Linux and macOS support is experimental and unverified. Treat programs and tests as trusted code.

[Language guide](GUIDE.md) · [Agent integration](AGENTS.md) · [Examples](examples/) · [Third-party notices](THIRD_PARTY.md)
