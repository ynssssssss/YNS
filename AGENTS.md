# Working with YNS

Run `.\yns.cmd bootstrap` after setup or compiler changes. Work from the repository root. Use trusted source only. Native tests execute code and the session is not a security sandbox.

## Short feedback loop

1. Use `.\yns.cmd outline FILE --json` to inspect names and `.\yns.cmd check FILE --json` to validate an edit.
2. Run `.\yns.cmd test FILE --changed --json` for quick feedback. The agent stores successful test inputs under the source directory's `build` folder. A skipped test did not run.
3. Before handing off, run `.\yns.cmd check FILE --full --json`, `.\yns.cmd test FILE --json` and build the intended executable. These commands read saved files. Check exit status and JSON `ok`.

## Long-lived client

Start `.\yns.cmd serve` and exchange one UTF-8 JSON object per line on stdin and stdout. Keep the process open between requests. For example, send these two lines in order.

```jsonl
{"id":1,"op":"test","file":"examples/live.yns","changed":true}
{"id":2,"op":"tick"}
```

- Include `source` for an unsaved entry file and `overlays` for imported files keyed by path relative to the working directory. Resend unsaved text on subsequent file loads. Supply the last successful `revision` to guard against stale updates.
- `checked` lists rechecked declarations. `reused` counts reused bodies. `affected` includes callers that can observe a change. A function body edit can change results without changing a caller's type. Use `op: test` with `changed: true` to exercise affected tests.
- On an error inspect `diagnostic`. If an edit is available, verify `expected` against the source before inserting `replacement`. Positions are one-based line and UTF-8 byte column. Recheck after applying. The [proof client](bench/proof.ps1) uses ASCII input.
- `tick` runs `fn step(state: u64) -> u64` with the session's current integer. A failed source check leaves the prior program available. This feature does not patch a running native process.
- For a failed property, send the returned `replay` object in the same session. The default search covers seeds 0 through 255. A passing bounded search is not a proof for all inputs.

## Scope

The fast engine covers scalar functions with `u64`, `bool`, limited strings, calls, loops, branches, tests and local imports. The interpreter limits recursion and instruction count. The experimental direct backend has additional I/O restrictions. Use the full native workflow for collections, richer types and projects. The command launcher can fall back for unsupported checks and changed tests. The session and direct backend report unsupported constructs.

Run `.\tests\agent.ps1` after changing the engine. Compare `.\bench\proof.ps1` with the [eight-step transcript](bench/agent-proof.json).

## Inspect and preview an edit

Load the entry file with `test` to establish a passing baseline, then send these requests separately in the same session. Substitute the actual revision from the baseline.

```jsonl
{"op":"context","name":"delta","revision":1}
{"op":"preview","file":"examples/live.yns","revision":1,"source":"fn delta(n:u64)->u64{n} test \"positive\" {assert delta(0)>0}"}
```

`context` reads the loaded program. The `symbol` object gives the declaration location, parameter and return types, direct `calls`, direct `callers` and transitively affected `tests`. Use the declaration key for tests, such as `test:square`.

`preview` takes a complete candidate entry file or imported `overlays`. It copies the session, checks the candidate and runs changed tests against the cached baseline. Supply the complete source to retain every test you want considered. Removed tests cannot run. The reply reports the live revision. A failed check returns a diagnostic. A successful check includes test results even when assertions fail. Neither outcome changes the live code, test cache, revision, state or files.

A preview copies the program in memory. The published check timings exclude that copy and test execution. To accept a candidate, resend the same source with `reload` and the original revision guard, then save the verified text separately. To replay a preview failure, merge the returned `replay` fields into the original preview request. Keep the original `file`, `source` and `overlays`. The engine omits source text from replies to keep them small.
