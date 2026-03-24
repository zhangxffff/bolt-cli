# MVP Query Path

## Summary
Stage `02` is the first real implementation stage in this repo. It extends the rehosted stub into a working one-shot query path: SQL plus explicit `--table name=path` bindings go into the Rust helper, come back as Substrait, run through a shared compatibility validator, convert through `bolt`, and execute with deterministic output.

This is the gate before the roadmap splits into ClickBench (`03`) and sqllogictest (`04`). The user-facing contract extends [Bolt CLI Argument Interface](./bolt-cli-argument-interface.md), and the shared validator work is defined in [Substrait Compatibility Layer Plan](./substrait-compatibility-layer.md).

## Scope Locked
- Support one-shot query execution only.
- Keep table registration explicit with repeatable `--table name=path`.
- Keep SQL planning in `rust/bolt_datafusion_frontend`.
- Keep runtime execution in this repo's C++ code, while consuming `bolt::bolt_engine`.
- Add only the minimum compatibility validator and diagnostics needed for deterministic failures.
- Do not add catalog, ClickBench-specific setup, or wider output formats here.

## Planned Files
- `cpp/cli/HelperClient.h`
- `cpp/cli/HelperClient.cpp`
- `cpp/runtime/BoltRuntime.h`
- `cpp/runtime/BoltRuntime.cpp`
- `cpp/substrait_compat/*`
- `rust/bolt_datafusion_frontend/src/*`
- `cpp/tests/*`

## Step Breakdown
1.1 Freeze the helper request and response schema for SQL, `dump_substrait`, and repeatable table bindings.
1.2 Implement explicit Parquet and ORC table registration in the Rust helper with DataFusion.
1.3 Land the minimum shared compatibility layer in this repo.
1.4 Build a production runtime in this repo that consumes Substrait and drives `bolt`.
1.5 Make `table` and `json` outputs deterministic enough for automation.
1.6 Add end-to-end tests for success and failure cases.
1.7 Freeze the MVP interface before `03` and `04` begin.

## Execution Status
| Field | Value |
| --- | --- |
| Status | in_progress |
| Owner | cli-mvp |
| Write Scope | `docs/roadmap/02-mvp-query-path.md`; `cpp/*`; `rust/bolt_datafusion_frontend/*` |
| Dependencies | `01`; [Bolt Dependency Boundary](./bolt-dependency-boundary.md) |
| Started At | 2026-03-24 UTC |
| Last Updated At | 2026-03-24 UTC |
| Completed At | TBD |
| Changed Files | `cpp/cli/CliRunner.h`; `cpp/cli/CliRunner.cpp`; `cpp/cli/Main.cpp`; `cpp/cli/HelperClient.h`; `cpp/cli/HelperClient.cpp`; `cpp/tests/CliRunnerTest.cpp`; `rust/Cargo.toml`; `rust/bolt_datafusion_frontend/Cargo.toml`; `rust/bolt_datafusion_frontend/src/lib.rs`; `rust/bolt_datafusion_frontend/src/main.rs` |
| Commands Run | `cmake --build _build/Release/_build/Release --target bolt_cli bolt_cli_test -- -j2`; `ctest --test-dir _build/Release/_build/Release -R bolt_cli_test --output-on-failure`; `cargo test --manifest-path rust/Cargo.toml -p bolt_datafusion_frontend`; `_build/Release/_build/Release/cpp/bolt-cli --format json --table hits=/tmp/hits.parquet --table users=/tmp/users.orc 'SELECT 1'`; `_build/Release/_build/Release/cpp/bolt-cli --format json --dump_substrait 'SELECT \"x\"\\nFROM t'` |
| Verification Result | first Stage `02` slice is green: CLI accepts repeatable `--table`, invokes the Rust helper through a real subprocess, and the helper emits structured JSON that echoes the frozen request schema |
| Review Result | self-reviewed |
| Next Action | replace the helper stub with DataFusion planning, then land the minimum compatibility validator before adding the Bolt runtime |

## Evidence And Verification
- Bolt-side execution references remain:
  - `bolt/substrait/SubstraitToBoltPlan.h`
  - `bolt/substrait/SubstraitToBoltExpr.h`
  - `bolt/substrait/BoltSubstraitSignature.h`
  - `bolt/examples/ScanAndSort.cpp`
  - `bolt/tool/trace/TraceReplayTaskRunner.*`
- Local DataFusion references remain:
  - `~/Workspace/datafusion/benchmarks/src/clickbench.rs`
  - `~/Workspace/datafusion/datafusion-cli/src/exec.rs`
  - `~/Workspace/datafusion/datafusion-cli/src/main.rs`
- The new repo already carries the CLI stub and optional DataFusion dependency, so the next implementation step is wiring, not repo shape.
- First landed Stage `02` slice:
  - CLI request schema is now frozen around `version`, `sql`, `dump_substrait`, and `tables`.
  - `cpp/cli/Main.cpp` strips repeatable `--table` bindings before calling `gflags`.
  - `cpp/cli/HelperClient.*` owns subprocess invocation and JSON request emission.
  - `rust/bolt_datafusion_frontend/src/lib.rs` parses the structured request and emits a structured stage-`02` stub response.
- Current verified CLI smoke output:
  - `{"status":"ok","planner":"stub","message":"bolt_datafusion_frontend stage02 stub","request":{"version":1,"sql":"SELECT 1","dump_substrait":false,"tables":[{"name":"hits","path":"/tmp/hits.parquet"},{"name":"users","path":"/tmp/users.orc"}]}}`
  - `{"status":"ok","planner":"stub","message":"bolt_datafusion_frontend stage02 stub","request":{"version":1,"sql":"SELECT \"x\"\\nFROM t","dump_substrait":true,"tables":[]}}`

## Decision Log
- Do not move execution logic back into the `bolt` repo.
- Keep the helper as a subprocess contract, not in-process FFI.
- Keep DuckDB as a reference tool only, not as the main parser path.
- Keep catalog out until optional Stage `07`.
- Freeze the initial helper contract before DataFusion planning so later runtime work does not keep reshaping CLI arguments.

## Blockers
- The helper protocol stub is now frozen, but it still does not plan SQL with DataFusion.
- More `bolt` packaging gaps may surface once Stage `02` begins including Substrait converter and runtime headers.

## Exit Criteria
- A single query is planned in Rust, validated locally, converted through `bolt`, and executed end to end.
- `table` and `json` outputs are deterministic and reusable by `03` and `04`.
- Unsupported features surface stable diagnostics instead of ad hoc converter errors.
