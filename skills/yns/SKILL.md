---
name: yns
description: Create, edit and verify YNS applications. Use for .yns code, the YNS compiler, and the YNS JSON agent protocol.
---

# YNS

Use the checkout's yns.cmd on Windows. Read AGENTS.md for the protocol. Run install.ps1 once when build/ynsc/ynsc.exe is missing.

1. For a new project run `yns.cmd init DIR expenses` for the native ledger, `contacts` for a SQLite form, `service` for HTTP, or `budget` for a small CLI. Use a new directory. Keep user data outside the repository.
2. For desktop, SQLite, collections and HTTP, use `yns.cmd outline FILE --json`, then `yns.cmd check FILE --full --json`. Follow the patterns in examples. Pass SQL values using parameters.
3. For scalar code start `yns.cmd serve` once. Send JSON lines. Load with test, inspect context by name, preview uncertain changes and apply an exact patch with the current revision. Use compact replies. Re-read the revision after every operation. Preserve all baseline tests. Opt into repair only for a spelling correction you can review.
4. Applied code lives in the session. Check the disk baseline before writing. Include any repaired token in the saved edit. Never assume a passing subset proves native correctness.
5. Run `yns.cmd verify FILE --json` for tests and an executable in one response. Verify observable behavior with disposable data in a temporary working directory. For services, use loopback and a finite request limit. Report failures, skipped tests and any unverified platforms.
