# Writing YNS

[YNS 3.1 preview](docs/3.1.md) uses language edition 1. Try `.\yns.cmd new app.yns` for one file or `.\yns.cmd init demo` for a project with `yns.json`. Run commands from the repository root, or use an absolute path to `yns.cmd` from your project.

```yns
fn total(values: [u64]) -> u64 {
    let result: u64 = 0
    for n in values { result = result + n }
    result
}

fn main() { print(total([3, 4, 5])) }
test "sum" { assert total([3, 4, 5]) == 12 }
```

Declare parameter types and the result after `->`. A final expression supplies the result. Use `let` for mutable locals and `//` for comments. An executable starts in `fn main()`. Import a local file with `use "value.yns"`.

See the [app walkthrough](docs/apps.md) for templates, the desktop form API, deterministic fixtures and target support. Run `.\yns.cmd verify FILE --json` to test and build in one invocation.

## Explore the native language

- [language.yns](examples/language.yns) uses enums, pattern matching, generic functions, `Option`, `Result` and error propagation with `?`.
- [vectors.yns](examples/vectors.yns) demonstrates vector operations. [matrix.yns](examples/matrix.yns) shows numerical work.
- [channel.yns](examples/channel.yns) and [tasks.yns](examples/tasks.yns) show how to coordinate work.
- [csv.yns](examples/csv.yns) and [service.yns](examples/service.yns) show data processing and services.

```powershell
.\yns.cmd outline examples/language.yns --json
.\yns.cmd check examples/language.yns --full --json
.\yns.cmd test examples/language.yns --json
.\yns.cmd native examples/language.yns
```

The last command prints the executable path. `run` builds and runs it. Use `test FILE --filter=TEXT --seed=N --json` to select tests and replay a property input. A successful check alone cannot guarantee that native compilation or execution will succeed.

## Compiler and tests

Bootstrap starts with the frozen C++ source in `bootstrap/stage0.cpp`, builds the YNS frontend from `bootstrap/seed.yns` and compares generated source across successive stages. The runtime and agent engine contain C++. For build verification run `.\tests\windows.ps1` and `.\tests\agent.ps1` after bootstrap. The optional `.\tests\http-windows.ps1` uses loopback networking.

For supported numeric programs, try `.\yns.cmd direct examples/live.yns`. This experimental backend emits a Windows x64 executable. See [agent integration](AGENTS.md) for the supported workflow.
