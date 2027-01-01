# Working with YNS

Run `.\yns.cmd bootstrap` after setup or compiler changes. Work from the repository root. Use trusted source only. Native tests execute code and the session is not a security sandbox.

Use [the 3.1 guide](docs/3.1.md) for search, proposals, rename and restore. Search reads saved files. Check `truncated` and `unresolved`. Review generated test expectations before accepting them. Keep snapshots private because they include source code.

## Full applications

Use `.\yns.cmd skill` for the [agent skill](skills/yns/SKILL.md). Create a project with `init DIR expenses`, `init DIR service` or `init DIR budget`. For saved native apps, `verify FILE --json` runs isolated tests and builds the executable if at least one test runs and all pass. Inspect `ok`, `passed`, `failed`, failing `results` and the success `path`. Use `test` for all records. The live session supports only the scalar subset.

## Compact edits

Use one `serve` process. Load the file once, then use the revision returned by the server. The following assumes a new session.

```jsonl
{"op":"test","file":"examples/live.yns","compact":true}
{"op":"preview","revision":1,"patch":{"from":"n + 1","to":"n + 3"},"compact":true}
{"op":"reload","revision":1,"patch":{"from":"n + 1","to":"n + 3"},"compact":true}
{"op":"test","changed":true,"compact":true}
```

- To test and accept a patch in one request, replace the last three lines with `{"op":"apply","revision":1,"patch":{"from":"n + 1","to":"n + 3"},"compact":true}`. Check `applied` and `revision`. Run baseline tests first. Apply requires at least one previously passing test, rejects deleted or rewritten baseline tests and requires at least one passing run with no failures. This does not guarantee coverage of every edit. A failed assertion keeps the old session.
- Add `"repair":true` to preview or apply to try one unambiguous suggested identifier correction in supplied source or overlays. Review the returned `repair` before saving. A repaired candidate reruns the full suite. On failure, retain the original request including the repair flag for replay. Reset advances the revision so earlier patch requests stay stale.
- `patch.from` must match exactly once, including spaces. Expand the surrounding text if ambiguous. `patch.to` replaces that literal text. To change an import, include `file` inside `patch` relative to the process working directory. Omit top-level `file`, `source` and `overlays`.
- A patch targets the last successfully loaded in-memory sources, including unsaved imports. Already loaded files keep their cached text even if disk changes. New imports can read from disk. Reload from disk explicitly to refresh. Preview discards the candidate. Reload changes only the session. Save separately after checking disk for conflicts.
- For a failed property, merge the replay fields into the original preview request and retain its patch. A stale revision requires inspecting the new baseline.
- `compact:true` applies to one request. It omits timing, engine and passing test records. Checks report `checked_count` and `affected_count` instead of name lists. Failure diagnostics, suggested edits, replay fields and test totals remain. Use `context` or `impact` for specific names. Omit `compact` for the full response.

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
