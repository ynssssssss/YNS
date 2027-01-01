<div align="center">

![YNS 3.1 preview. A five-request edit session used 495 tool-message tokens.](docs/yns.svg)

**A programming language that tells coding agents what changed, what broke, and what to test next.**

[Get started](#get-started) · [Agent skill](skills/yns/SKILL.md) · [Language guide](GUIDE.md) · [Benchmarks](BENCHMARKS.md) · [What's new](docs/3.1.md)

</div>

YNS builds native Windows apps and gives AI agents a live session for editing small functions. An agent can ask who calls a function, send a patch, run the affected tests and keep the last working revision if the change fails.

- **Spend less context on repeated code.** In a seven-request YNS session with 1,000 extra functions, compact patches and replies cut tool traffic from **67,005 to 15,592 tokens**. [See the counts](#how-many-tokens-does-an-edit-use)
- **Get feedback on a small change.** In a generated 101-file project, YNS rechecked one declaration, reused 25,100 and ran one of 100 tests in **50 ms** median. [See the timings](#how-fast-is-feedback)
- **Recover from mistakes.** A failed property test returns a small failing input and a replay request. A misspelled name can come back with a source location and a suggested replacement. [Inspect the transcript](bench/agent-proof.json)

> [!NOTE]
> **3.1 preview** · The live agent engine supports a scalar subset. Use the full compiler for desktop, database and HTTP apps. Native apps cannot hot-swap code yet.

## Get started

From this checkout on Windows x64, run PowerShell 7 in a trusted working directory. Setup downloads the pinned Microsoft C++ tools and Windows SDK into `.tools` and builds YNS.

```powershell
.\install.ps1
.\yns.cmd test examples/live.yns --changed --json
.\yns.cmd run examples/live.yns
```

Both tests pass and the program prints `42`. Functions and tests live in [the same file](examples/live.yns).

```yns
fn delta(n: u64) -> u64 { n + 1 }
fn step(state: u64) -> u64 { delta(state) }
fn square(n: u64) -> u64 { n * n }

fn main() { print(step(41)) }

test "step increases" (seed: u64) { assert step(seed) > seed }
test "square" { assert square(6) == 36 }
```

**Or give your coding agent this prompt**

> Read AGENTS.md and skills/yns/SKILL.md. In one YNS session, load examples/live.yns, inspect the callers of delta and preview changing n + 1 to n + 0. Show me the smallest failing input. Then apply n + 3 in memory and report which tests ran. Leave the file unchanged.

## Watch an agent fix a broken edit

Paste this block into PowerShell after setup. Each line sends one request to the same YNS process.

```powershell
@(
    '{"op":"test","file":"examples/live.yns","compact":true}'
    '{"op":"preview","revision":1,"patch":{"from":"n + 1","to":"n + 0"},"compact":true}'
    '{"op":"apply","revision":1,"patch":{"from":"n + 1","to":"n + 3"},"compact":true}'
    '{"op":"tick","compact":true}'
) | .\yns.cmd serve
```

| Request | What the agent learns |
|---|---|
| `test` | Two tests pass. The session starts at revision 1. |
| `preview` | `step increases` fails at seed **0**. The unrelated `square` test is skipped. Revision 1 remains usable. |
| `apply` | The fix passes. YNS reuses five of six declarations and accepts revision 2 in memory. |
| `tick` | The updated function advances state from 0 to **3**. The source file stays untouched. |

For a larger change, [search within a byte budget, rename across files, merge proposals or restore a checkpoint](docs/3.1.md). The [agent protocol](AGENTS.md) describes revision checks and failure replay.

## How fast is feedback?

![Fresh checks of 25,000 functions took 1,182 ms with YNS 3.1 and 3,853 ms with Blood. In an earlier 1,002-function benchmark YNS 2.0 took 51 ms, Node.js 112 ms and MSVC 120 ms.](docs/feedback.svg)

On **25,000 generated functions**, the YNS 3.1 scalar checker returned in **69% less time** than Blood 0.0.28's offline package check. The function bodies matched. Entry points, package work and validation differed. The second group is a separate YNS 2.0 experiment with MSVC and Node's JavaScript syntax checker.

These comparisons include process startup. They measure how long a tool takes to respond. They cannot establish which language lets an AI model finish an app faster or with fewer mistakes.

[25,000-function samples](bench/large-check.json) · [Earlier C++ and JavaScript samples](bench/comparison.json) · [Methods and versions](BENCHMARKS.md)

### Keep the session open

![Median time for one saved edit and the affected test fell from 765 ms in YNS 3.0 to 50 ms in YNS 3.1.](docs/scale.svg)

The first run took **811 ms** in YNS 3.1. Each later edit changed one constant in a project with independent modules. The harness checked program output after every edit. Changes to a shared API may invalidate much more code. [Reproduce the experiment](bench/scale.cjs) · [3.1 samples](bench/scale.json) · [3.0 samples](bench/scale-30.json)

## How many tokens does an edit use?

![In seven exchanges compact YNS cut traffic from 1,002 to 587 tokens for a small file and from 67,005 to 15,592 tokens with 1,000 extra functions.](docs/messages.svg)

Both clients sent the initial source, inspected a function, tried a failing change, loaded a passing change and checked the resulting state. One resent the full file for each edit. The other sent patches and requested compact replies. In the larger example, the initial file alone accounts for most of the remaining traffic.

The **495-token** example in the banner uses five requests on the small file. It combines a successful preview, reload and test into one `apply`. These are YNS tool-message counts with `o200k_base`. They exclude model reasoning, prompts and chat history. No competing language was measured for token use.

[Raw counts for two tokenizers](bench/tokens.json) · [Token harness](bench/tokens.cjs) · [Replay the agent checks](bench/proof.ps1)

## Build a real app

After setup, create a SQLite expense tracker, run its tests and launch it from its own data directory.

```powershell
.\yns.cmd init ledger expenses
$report = .\yns.cmd verify ledger/main.yns --json | ConvertFrom-Json
if (!$report.ok) { throw ($report | ConvertTo-Json -Depth 6) }
Push-Location ledger
try { & $report.path } finally { Pop-Location }
```

| Example | What to explore |
|---|---|
| [Expense tracker](examples/expenses.yns) | SQLite, a category chart, CSV export, a CLI and a loopback HTTP service |
| [Contacts](examples/contacts.yns) | A configurable Windows form that saves and searches records |
| [Gateway](examples/gateway.yns) | HTTP dispatch with a [separately tested router](examples/routes.yns) |
| [Contracts](examples/contracts.yns) | Range types, generated JSON and declared capabilities |
| [Schedules](examples/schedules.yns) | Finding the shortest sequence of actions that breaks an invariant |

Reusing runtime headers cut median full check time from **7.51 s to 1.80 s** for the HTTP service and **9.67 s to 1.72 s** for the ledger. Each check included test bodies. [App walkthrough](docs/apps.md) · [Paired measurements](bench/apps.json)

<details>
<summary>Earlier native runtime comparisons with C++, C# and JavaScript</summary>

![YNS 2.0 had the lowest median for vectors, recursion and primes. C++ led on text.](docs/runtime.svg)

The [2.0 measurements](BENCHMARKS.md#earlier-yns-20-preview-measurements) include startup and use 12 runs per workload on one Windows machine. These are program execution times, separate from agent feedback.

</details>

## Platform and toolchain

The [compiler frontend](bootstrap/seed.yns) is written in YNS. Full native builds use C++ and MSVC. The [agent engine](agent/) also has an experimental `direct` command that emits Windows x64 executables without a C++ compiler after bootstrap. Live updates currently preserve one unsigned integer.

Windows native development requires neither Node.js nor Clang. Optional WASI builds use Clang. Some benchmark scripts use Node.js. Linux and macOS support is experimental and unverified. Run trusted programs and tests only.

[MIT license](LICENSE) · [Third-party notices](THIRD_PARTY.md) · [Examples](examples/) · [Agent integration](AGENTS.md)
