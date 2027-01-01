# Building an app with YNS 3.0 preview

## Windows setup

In PowerShell 7 from the checkout, run `.\install.ps1`. It downloads the pinned Microsoft build tools and Windows SDK under `.tools`, bootstraps the compiler and runs a smoke test. If you already have the matching package layout, set `YNS_DESKTOP` to its root. Commands use the local checkout. Installation leaves PATH unchanged.

## A local expense tracker

```powershell
.\yns.cmd init ledger expenses
.\yns.cmd test ledger/main.yns --json
$exe = .\yns.cmd build ledger/main.yns
if ($LASTEXITCODE) { throw "Build failed" }
Push-Location ledger
try {
    & $exe add Lunch 1250
    & $exe add Fuel 200
    & $exe list
    & $exe export
    & $exe
} finally { Pop-Location }
```

The two entries total 1,450 cents on a fresh database. The dark Win32 form displays totals and a horizontal bar chart by category. Use Add to record an expense, Refresh to reload and Export to write CSV. Category names start with an ASCII letter and contain up to 30 letters, digits, spaces, underscores or hyphens. Enter positive whole cents up to nine digits.

The current working directory determines where the app opens `expenses.db` and replaces `expenses.csv`. Run from a dedicated directory. The database is an ordinary local SQLite file. The example is intended for disposable demo data.

Run `& $exe serve 8080 2` from that directory to answer two requests on loopback. In another shell, run the following.

```powershell
Invoke-RestMethod http://127.0.0.1:8080/summary
Invoke-RestMethod http://127.0.0.1:8080/expenses.csv
```

The API is read-only and has no authentication. Other local processes can read the responses while it runs. A limit of zero serves until stopped.

## Building blocks

- [Ledger](../examples/expenses.yns) uses `desktop_form(title, firstLabel, secondLabel, handler)`. The handler receives a command (`add`, `export`, or `list`) and two strings. It returns `Result<str>` for the output panel or error dialog. This is a fixed two-field form with synchronous callbacks.
- [Service](../examples/service.yns) shows HTTP routing. Generate it with `yns.cmd init api service`. The server accepts a callback with method, path and body. It returns plain text with status 200 for success and 400 for errors.
- [Budget](../examples/budget.yns) is a scalar CLI for experimenting with the agent, native and WASI backends. Generate it with `yns.cmd init tool budget`.
- [Fixtures](../examples/fixtures.yns) demonstrates a virtual clock starting at the Unix epoch, simulated sleeps and method/URL fixtures inside `provide MemFs`. Outbound HTTP calls without a fixture return an error. The fixture ignores request bodies. Tasks inherit the shared context. Concurrent scheduling remains nondeterministic. SQLite, sockets and processes retain host access.
- Native iteration rejects direct structural mutation of a named collection. Compound iteration expressions capture a snapshot to protect against invalidated iterators. The compiler does not provide a general ownership or lifetime proof.

## Targets and verification

| Target | Entry point | Status |
|---|---|---|
| Windows x64 | `yns.cmd build FILE` | Tested with MSVC. The agent and direct backend have narrower coverage. |
| WASI preview 1 | `yns.cmd wasm examples/budget.yns` | Tested budget CLI with WASI SDK 30. Set `YNS_WASI_CXX` to the SDK's clang++.exe. Run `node tests/wasi.cjs` for the optional smoke test. Threaded and Windows host APIs are outside this target. |
| Linux and macOS | `sh yns.sh bootstrap` | Experimental host driver. Requires a C++17 compiler and POSIX shell. Syntax checked only. No cross-compilation from Windows. |

On POSIX try `sh yns.sh test examples/budget.yns`, `sh yns.sh run examples/budget.yns` with a decimal on stdin, or `sh yns.sh serve`. The driver supports explicit files and local imports. Windows forms, Windows HTTP client, direct PE output, manifest handling and isolated test execution are excluded.

For the Windows suite run `tests/windows.ps1`, `tests/agent.ps1` and `tests/v3.ps1` from PowerShell 7. The last script builds a fresh ledger, opens a loopback socket and adds an entry through the native window, verifies the chart and export, refreshes the view and closes the window. Use `-SkipDesktop` on a headless machine.

Native builds translate the entry again and can skip compilation when generated C++, driver, runtime headers, selected environment settings and binary digest match. Tests still execute. Keep workspaces trusted. Set `YNS_NO_CACHE=1` after replacing the SDK or libraries in place, or to force recompilation. Avoid concurrent builds targeting the same output.
