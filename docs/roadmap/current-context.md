# Current Context Snapshot

Captured at: 2026-03-24 UTC

## Summary
- Primary implementation repo: `~/Workspace/bolt-cli`
- Engine and Conan provider repo: `~/Workspace/bolt`
- Stage `02` is closed as a Parquet-only MVP.
- Stage `03` now has a first runnable ClickBench harness slice that invokes `bolt-cli` and writes a ledger.
- Stage `04` remains at the sqllogictest classifier-library scaffold stage.

## Current Stage Status
- `00`: done
- `01`: done
- `02`: done
  - Scope frozen to:
    - one-shot SQL only
    - no-table queries such as `SELECT 1`
    - explicit Parquet `--table name=path`
    - stable `compatibility_gap`, `runtime_error`, and `protocol_error`
  - Explicitly deferred:
    - ORC
    - richer table formatting
    - wider Substrait relation coverage
    - catalog support
- `03`: in progress
  - local ClickBench harness now exists under `benchmarks/clickbench/`
  - seed ledger verified against local `hits.parquet`
- `04`: in progress
  - seed `bolt_sqllogictest` classifier crate exists under `rust/bolt_sqllogictest/`

## Recent Commits
### `bolt-cli`
- `1fad4e9` `feat: close stage 02 and start stage 03/04 scaffolding`
- `7082673` `feat: implement stage 02 parquet mvp path`
- `ba3b56b` `feat: start stage 02 helper contract wiring`
- `b062b0d` `feat: bootstrap standalone bolt-cli repo`

### `bolt`
- `9ffc605` `build: expose substrait support for external cli consumer`
- `f75115f` `build: fix bolt editable conan layout for external consumers`

## Verified State
These commands passed against `~/Workspace/bolt-cli` after the latest local changes:

```bash
ctest --test-dir /home/zhangxffff/Workspace/bolt-cli/_build/Release/_build/Release -R 'bolt_cli(_compat|_runtime)?_test' --output-on-failure
cargo test --manifest-path /home/zhangxffff/Workspace/bolt-cli/rust/Cargo.toml
cd /home/zhangxffff/Workspace/bolt-cli && python3 -m unittest discover -s benchmarks/clickbench/tests -p 'test_*.py'
cd /home/zhangxffff/Workspace/bolt-cli && python3 benchmarks/clickbench/clickbench.py run --bolt-cli ./_build/Release/_build/Release/cpp/bolt-cli --dataset /home/zhangxffff/Workspace/ClickBench/spark-gluten/hits.parquet --all --output /tmp/clickbench-ledger.json
python3 -m json.tool /tmp/clickbench-ledger.json
git -C /home/zhangxffff/Workspace/bolt-cli diff --check -- benchmarks/clickbench/clickbench.py benchmarks/clickbench/queries/manifest.json benchmarks/clickbench/queries/q19.sql benchmarks/clickbench/tests/test_clickbench.py docs/roadmap/03-clickbench-and-compatibility.md docs/roadmap/current-context.md
```

## What Exists Now
### Stage `02`
- Rust helper plans SQL with DataFusion and emits Substrait.
- C++ runtime executes supported Substrait plans through `bolt::bolt_engine`.
- Named-table scans are rebound to local files through explicit `--table`.
- Current close-out tests lock:
  - `SELECT 1`
  - Parquet `--table`
  - `--dump_substrait`
  - aggregate -> `compatibility_gap`
  - missing binding -> `runtime_error`
  - malformed helper plan payload -> `protocol_error`

### Stage `03`
- `benchmarks/clickbench/clickbench.py`
  - loads repo-local query manifest
  - rewrites `hits_raw -> hits` setup into one-shot SQL with `WITH hits AS (...)`
  - builds `bolt-cli --format json --table hits_raw=...` commands
  - executes the CLI and writes a machine-readable ledger
  - classifies `bolt-cli` JSON into:
    - `pass`
    - `frontend_gap`
    - `compatibility_gap`
    - `converter_gap`
    - `runtime_gap`
- Active seed corpus:
  - `benchmarks/clickbench/queries/q0.sql`
  - `benchmarks/clickbench/queries/q19.sql`
  - `benchmarks/clickbench/queries/q2.sql`
- Verified seed ledger buckets:
  - `q0 -> compatibility_gap`
  - `q19 -> runtime_gap`
  - `q2 -> compatibility_gap`
- Unit tests:
  - `benchmarks/clickbench/tests/test_clickbench.py`

### Stage `04`
- Rust crate:
  - `rust/bolt_sqllogictest/`
- Current scope:
  - parse current `bolt-cli` JSON
  - classify into:
    - `Pass`
    - `FrontendGap`
    - `CompatibilityGap`
    - `RuntimeError`
    - `ProtocolError`
    - `UnknownError`
- Unit tests live in:
  - `rust/bolt_sqllogictest/src/lib.rs`

## Uncommitted Changes In `bolt-cli`
At capture time:

```text
 M benchmarks/clickbench/clickbench.py
 M benchmarks/clickbench/queries/manifest.json
 M benchmarks/clickbench/tests/test_clickbench.py
 M docs/roadmap/03-clickbench-and-compatibility.md
?? benchmarks/clickbench/queries/q19.sql
?? docs/roadmap/current-context.md
```

Meaning:
- Stage `03` now has runnable harness code and a verified seed ledger.
- The active local worktree now includes both the runnable Stage `03` harness slice and the Stage `03` roadmap update, while this snapshot file remains intentionally uncommitted.

## Uncommitted Changes In `bolt`
These remain in `~/Workspace/bolt` and were not touched as part of the latest `bolt-cli` progress:

```text
 M bolt/tool/cli/tests/CliRunnerTest.cpp
 M rust/bolt_datafusion_frontend/src/main.rs
?? CLAUDE.md
?? bolt-cli.md
?? failed*.log
?? issue.md
?? opencode.log
?? pr.md
?? rust/bolt_sqllogictest/
?? rust/target/
?? stdout.log
```

Treat those as unrelated local dirt unless explicitly revisiting the old monorepo implementation.

## Important Notes
- The current Stage `03` `frontend_gap` bucket is heuristic. The Stage `02` contract does not emit it explicitly.
- The harness currently assumes local Parquet input and explicit `hits_raw` binding.
- Full ClickBench fidelity may still require helper-side table options such as `binary_as_string=true`.
- `04` currently depends on `rust/Cargo.toml` including `bolt_sqllogictest` in the workspace.

## Recommended Next Steps
1. Commit the current Stage `03` harness slice once you are satisfied with the seed ledger behavior.
2. Decide whether to expand the corpus breadth first or add helper-side table options first.
3. Advance Stage `04` by turning `bolt_sqllogictest` from a classifier library into a minimal runner that can execute a smoke `.slt` file through `bolt-cli`.
4. Keep `bolt` untouched unless a new external-consumer packaging gap is proven by build or link failure.
