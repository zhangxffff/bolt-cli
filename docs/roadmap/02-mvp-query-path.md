# MVP Query Path

## Summary
Stage `02` is the first real implementation stage in this repo. It extends the rehosted stub into a working one-shot query path: SQL plus explicit `--table name=path` bindings go into the Rust helper, come back as Substrait, run through a shared compatibility validator, convert through `bolt`, and execute with deterministic output.

The Stage `02` MVP is now intentionally narrowed to a Parquet-first scope:
- no-table queries such as `SELECT 1`
- explicit single-table Parquet bindings through repeatable `--table`
- stable `compatibility_gap` failures for unsupported Substrait shapes such as aggregate

ORC is no longer treated as a Stage `02` blocker. It is deferred until a later stage or a separate follow-up slice.

This is the gate before the roadmap splits into ClickBench (`03`) and sqllogictest (`04`). The user-facing contract extends [Bolt CLI Argument Interface](./bolt-cli-argument-interface.md), and the shared validator work is defined in [Substrait Compatibility Layer Plan](./substrait-compatibility-layer.md).

## Scope Locked
- Support one-shot query execution only.
- Keep table registration explicit with repeatable `--table name=path`.
- Keep Stage `02` file-backed execution scoped to local Parquet bindings.
- Keep SQL planning in `rust/bolt_datafusion_frontend`.
- Keep runtime execution in this repo's C++ code, while consuming `bolt::bolt_engine`.
- Add only the minimum compatibility validator and diagnostics needed for deterministic failures.
- Keep unsupported relation families, including aggregate, behind stable validator diagnostics until they are explicitly enabled and tested.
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
1.2 Implement explicit Parquet table registration in the Rust helper with DataFusion, and defer ORC.
1.3 Land the minimum shared compatibility layer in this repo.
1.4 Build a production runtime in this repo that consumes Substrait and drives `bolt`.
1.5 Make `table` and `json` outputs deterministic enough for automation.
1.6 Add end-to-end tests for the supported Parquet/no-table path plus stable negative cases.
1.7 Freeze the Parquet-only MVP interface before `03` and `04` begin.

## Close-Out Result
- The Stage `02` contract is now frozen for downstream consumers:
  - `--format json` appends deterministic `runtime`, `schema`, `rows`, and `row_count` on success
  - `--format table` prints deterministic row strings, one row per line
  - helper payload failures are classified as `protocol_error`
  - unsupported but recognized plans are classified as `compatibility_gap`
  - runtime-side failures such as missing explicit table bindings are classified as `runtime_error`
- Final close-out verification is intentionally limited to the declared Parquet-only MVP surface:
  - `SELECT 1`
  - `SELECT * FROM data LIMIT 1` with explicit Parquet `--table`
  - `--dump_substrait`
  - aggregate returning `unsupported_rel.aggregate`
  - malformed helper plan payload returning `protocol_error`
  - missing explicit `--table` binding returning `runtime_error`
- ORC, richer formatting, and wider relation support remain deferred beyond Stage `02`.

## Execution Status
| Field | Value |
| --- | --- |
| Status | done |
| Owner | cli-mvp |
| Write Scope | `docs/roadmap/02-mvp-query-path.md`; `cpp/*`; `rust/bolt_datafusion_frontend/*` |
| Dependencies | `01`; [Bolt Dependency Boundary](./bolt-dependency-boundary.md) |
| Started At | 2026-03-24 UTC |
| Last Updated At | 2026-03-24 UTC |
| Completed At | 2026-03-24 UTC |
| Changed Files | `cpp/cli/CliRunner.h`; `cpp/cli/CliRunner.cpp`; `cpp/cli/Main.cpp`; `cpp/cli/HelperClient.h`; `cpp/cli/HelperClient.cpp`; `cpp/cli/HelperResponse.h`; `cpp/cli/HelperResponse.cpp`; `cpp/runtime/BoltRuntime.h`; `cpp/runtime/BoltRuntime.cpp`; `cpp/substrait_compat/*`; `cpp/tests/CliRunnerTest.cpp`; `cpp/tests/CompatibilityValidatorTest.cpp`; `cpp/tests/BoltRuntimeTest.cpp`; `rust/Cargo.toml`; `rust/bolt_datafusion_frontend/Cargo.toml`; `rust/bolt_datafusion_frontend/src/lib.rs`; `rust/bolt_datafusion_frontend/src/main.rs` |
| Commands Run | `ctest --test-dir _build/Release/_build/Release -R 'bolt_cli(_compat|_runtime)?_test' --output-on-failure`; `cargo test --manifest-path rust/Cargo.toml -p bolt_datafusion_frontend`; `cmake --build _build/Release/_build/Release --target bolt_cli -- -j2`; `_build/Release/_build/Release/cpp/bolt-cli --format json 'SELECT 1'`; `_build/Release/_build/Release/cpp/bolt-cli --format json --dump_substrait 'SELECT 1'`; `_build/Release/_build/Release/cpp/bolt-cli --format json --table data=/home/zhangxffff/Workspace/datafusion/datafusion/substrait/tests/testdata/data.parquet 'SELECT * FROM data LIMIT 1'`; `_build/Release/_build/Release/cpp/bolt-cli --format json 'SELECT COUNT(*) FROM (VALUES (1)) AS t(x)'` |
| Verification Result | Stage `02` is green for the narrowed Parquet-only MVP: the CLI freezes the helper contract, plans with DataFusion, validates unsupported Substrait, rewrites local named-table bindings, executes no-table plus single-table Parquet plans through Bolt, and returns deterministic JSON rows plus stable error categories |
| Review Result | self-reviewed |
| Next Action | hand the frozen JSON/error contract to `03` and `04` |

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
- Second landed Stage `02` slice:
  - The Rust helper now creates a real `SessionContext`, plans SQL with DataFusion, and converts the optimized logical plan to Substrait.
  - Planner output now includes `logical_plan` plus `substrait_plan_base64`, and `substrait_plan_json` when `dump_substrait=true`.
  - Explicit Parquet table bindings are now exercised end to end in tests and CLI smoke.
  - ORC is explicitly deferred from the Stage `02` close-out boundary.
- Third landed Stage `02` slice:
  - `cpp/substrait_compat/*` now owns the minimum compatibility validator and stable `compatibility_gap` diagnostics.
  - Unsupported plans now fail before runtime execution with structured diagnostics, for example aggregate queries returning `unsupported_rel.aggregate`.
- Fourth landed Stage `02` slice:
  - `cpp/runtime/BoltRuntime.*` now rewrites DataFusion `namedTable` reads into `local_files` using repeatable `--table` bindings.
  - The same runtime path also normalizes `FetchRel.countExpr` and `FetchRel.offsetExpr` into the deprecated scalar fields that the current `bolt` converter still consumes.
  - Supported plans now execute through `bolt::bolt_engine` and append deterministic `runtime`, `schema`, `row_count`, and `rows` fields to the helper JSON response.
- Close-out tests added on top of that slice now lock:
  - helper payload parse failures as `protocol_error`
  - missing explicit `--table` bindings for `namedTable` scans as `runtime_error`
  - `--dump_substrait` preserving helper-side `substrait_plan_json` while runtime fields are appended
- Current verified CLI smoke output:
  - `{"rows":["{1}"],"row_count":1,"schema":"ROW<n1_0:BIGINT>","runtime":"bolt",...,"sql":"SELECT 1",...,"status":"ok"}`
  - `{"rows":["{1, 2, [0->0] 2020-01-01, false, 4294967296, [0->0] 'a'}"],"row_count":1,"schema":"ROW<n0_0:BIGINT,n0_1:DOUBLE,n0_2:VARCHAR,n0_3:BOOLEAN,n0_4:BIGINT,n0_5:VARCHAR>","runtime":"bolt",...,"sql":"SELECT * FROM data LIMIT 1",...,"status":"ok"}`
  - `{"diagnostics":[{"code":"unsupported_rel.aggregate",...}],"category":"compatibility_gap","status":"error",...}`
  - `{"category":"protocol_error",...,"message":"...Failed to parse Substrait plan returned by helper..."}` for malformed helper plan payloads
  - `{"category":"runtime_error",...,"message":"...Missing --table binding for Substrait named table..."}` for named-table plans without explicit bindings

## Decision Log
- Do not move execution logic back into the `bolt` repo.
- Keep the helper as a subprocess contract, not in-process FFI.
- Keep DuckDB as a reference tool only, not as the main parser path.
- Keep catalog out until optional Stage `07`.
- Freeze the initial helper contract before DataFusion planning so later runtime work does not keep reshaping CLI arguments.
- Keep the helper response transport JSON-based for now, but include `substrait_plan_base64` so later C++ runtime work can consume real protobuf bytes without changing the subprocess contract again.
- Close Stage `02` against a Parquet-only MVP instead of holding it open for ORC.
- Keep aggregate behind the validator until the end-to-end Substrait-to-Bolt path is explicitly enabled and verified.
- Keep the DataFusion-to-Bolt bridge logic that is specific to current compatibility gaps in this repo for now, specifically:
  - `namedTable -> local_files` rebinding from `--table`
  - `FetchRel.countExpr/offsetExpr -> count/offset` normalization

## Blockers
- No active blockers remain for the narrowed Parquet-only Stage `02` MVP.
- ORC remains unimplemented in the current helper path, but it is now a deferred follow-up rather than a close-out blocker.
- More `bolt` public-surface gaps are still possible as the external runtime path expands. The current slice already required:
  - editable Conan include/lib fixes
  - a public-header hash fix in `bolt/type/HugeInt.h`
  - a public-header decimal string conversion fix in `bolt/type/DecimalUtil.h`
  - avoiding `parse::registerTypeResolver()` because it is not linked into `bolt::bolt_engine`

## Exit Criteria
- A single query is planned in Rust, validated locally, converted through `bolt`, and executed end to end.
- The verified execution surface covers no-table queries and explicit single-table Parquet scans.
- `table` and `json` outputs are deterministic and reusable by `03` and `04`.
- Unsupported features, including aggregate, surface stable diagnostics instead of ad hoc converter errors.
