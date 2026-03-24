# Sqllogictest And CI

## Summary
Stage `04` makes `sqllogictest` a first-class part of this repo and wires it into CI so functional coverage and regression detection are not optional extras.

This stage is intentionally parallel to `03` after `02` lands, but it owns the test harness and CI path, not benchmark compatibility.

The execution strategy for this stage is now coverage-first rather than feature-first. The primary goal is to maximize the number of upstream testcases that can be parsed, executed, and classified quickly by prioritizing the highest-coverage testcase patterns first and recording clearly unsupported patterns into dedicated TODO/history docs instead of letting them block the loop.

## Scope Locked
- Build a sqllogictest runner around the stable Stage `02` CLI contract.
- Layer the corpus into smoke, curated upstream imports, and larger nightly coverage.
- Reuse stable diagnostic codes from [Substrait Compatibility Layer Plan](./substrait-compatibility-layer.md).
- Keep the runner outside the core C++ CLI implementation.
- Prefer testcase-pattern coverage growth over narrow feature completeness.
- Treat unsupported testcase patterns as explicit backlog items in dedicated docs instead of keeping them in unresolved implementation limbo.
- Allow file-level parallel execution for sqllogictest runs, capped at `12` workers.

## Step Breakdown
1.1 Build a first-class sqllogictest runner around the Stage `02` JSON/error contract.
1.2 Define corpus sync, layering, and known-failure metadata.
1.3 Reuse shared diagnostics for unsupported plans, known failures, and skip reasons.
1.4 Emit machine-readable failure reports plus human summaries.
1.5 Wire PR, optional medium, and nightly CI entrypoints.
1.6 Rank testcase patterns by coverage value, implement them in descending order, and log per-round coverage deltas plus unsupported-pattern TODOs.

## Execution Status
| Field | Value |
| --- | --- |
| Status | in_progress |
| Owner | cli-sqllogictest-ci |
| Write Scope | `docs/roadmap/04-sqllogictest-and-ci.md`; `rust/bolt_sqllogictest/*`; `rust/Cargo.toml`; CI config |
| Dependencies | `02`; parallel with `03` |
| Started At | 2026-03-24 UTC |
| Last Updated At | 2026-03-24 UTC |
| Completed At | TBD |
| Changed Files | `.github/workflows/pr-smoke.yml`; `rust/bolt_sqllogictest/Cargo.toml`; `rust/bolt_sqllogictest/fixtures/smoke.slt`; `rust/bolt_sqllogictest/fixtures/smoke.known_failures.json`; `rust/bolt_sqllogictest/fixtures/real_smoke.slt`; `rust/bolt_sqllogictest/fixtures/curated/baseline.slt`; `rust/bolt_sqllogictest/fixtures/curated/diagnostics.slt`; `rust/bolt_sqllogictest/fixtures/curated/diagnostics.known_failures.json`; `rust/bolt_sqllogictest/src/lib.rs`; `rust/bolt_sqllogictest/src/main.rs`; `rust/bolt_sqllogictest/tests/runner_cli.rs`; `docs/roadmap/04-sqllogictest-and-ci.md` |
| Commands Run | `cargo test --manifest-path rust/Cargo.toml -p bolt_sqllogictest`; `cargo test --manifest-path rust/Cargo.toml -p bolt_sqllogictest binary_runs_fixture_directory_and_reports_per_fixture_summaries -- --exact --nocapture`; `cargo test --manifest-path rust/Cargo.toml -p bolt_sqllogictest binary_runs_fixture_and_prints_machine_readable_report -- --exact --nocapture`; `cargo run --manifest-path rust/Cargo.toml -p bolt_sqllogictest --bin bolt_sqllogictest -- --bolt-cli /tmp/.../fake-bolt-cli --fixture rust/bolt_sqllogictest/fixtures/smoke.slt`; `cargo run --manifest-path rust/Cargo.toml -p bolt_sqllogictest --bin bolt_sqllogictest -- --bolt-cli /tmp/.../fake-bolt-cli --fixture rust/bolt_sqllogictest/fixtures/curated`; `cargo run --manifest-path rust/Cargo.toml -p bolt_sqllogictest --bin bolt_sqllogictest -- --bolt-cli ./_build/Release/_build/Release/cpp/bolt-cli --fixture rust/bolt_sqllogictest/fixtures/real_smoke.slt`; `python3 -m unittest benchmarks.clickbench.tests.test_clickbench`; `cargo run --manifest-path rust/Cargo.toml -p bolt_sqllogictest --bin bolt_sqllogictest -- --bolt-cli /tmp/fake-bolt-cli.sh --fixture rust/bolt_sqllogictest/fixtures/smoke.slt > .ci-artifacts/sqllogictest-smoke-report.json` |
| Verification Result | passed for the expanded repo-local corpus slice: `--fixture` now accepts either a single `.slt` file or a directory of `.slt` fixtures; the runner preserves the existing top-level machine-readable summary/results schema while adding deterministic per-fixture subreports; the new curated repo-local layer lives under `rust/bolt_sqllogictest/fixtures/curated/`; stub-driven unit and integration tests are green; the smoke and real-smoke single-file flows still work |
| Review Result | self-reviewed |
| Next Action | switch Stage `04` into the coverage-first loop described in [Sqllogictest Coverage Drive](./sqllogictest-coverage-drive.md), starting with `query:basic`, then `query:rowsort`, while recording every round in [Testcase Coverage History](./testcase-coverage-history.md) and unsupported patterns in [Testcase Pattern TODO](./testcase-pattern-todo.md) |

## Evidence And Verification
- Local DataFusion references:
  - `~/Workspace/datafusion/datafusion/sqllogictest/bin/sqllogictests.rs`
  - `~/Workspace/datafusion/datafusion/sqllogictest/src/engines/datafusion_engine/runner.rs`
  - `~/Workspace/datafusion/datafusion/sqllogictest/src/test_context.rs`
- The runner is expected to be a thin wrapper over the CLI contract, not a second embedded engine entrypoint.
- The first landed slice was a repo-local `rust/bolt_sqllogictest` crate that classifies current `bolt-cli` JSON output into machine-readable sqllogictest-facing buckets:
  - `Pass`
  - `FrontendGap`
  - `CompatibilityGap`
  - `RuntimeError`
  - `ProtocolError`
  - `UnknownError`
- Stage `04A` now wraps that classifier in a minimal subprocess runner:
  - reads a repo-local smoke fixture from `rust/bolt_sqllogictest/fixtures/smoke.slt`
  - supports a narrow but useful `statement <expectation>` subset
  - invokes `bolt-cli --format json <sql>`
  - reuses `classify_cli_output` as the only JSON interpretation layer
  - prints a machine-readable JSON report with summary counts and per-case records
- The runner now accepts either:
  - a single fixture file via `--fixture path/to/file.slt`
  - a fixture directory via `--fixture path/to/directory`
- Directory runs are deterministic and repo-local:
  - only direct `.slt` children are included
  - files are executed in sorted path order
  - each fixture still uses its own `.known_failures.json` sidecar when present
- The current smoke corpus covers:
  - `SELECT 1`
  - a bad SQL case via `statement error`
  - one `compatibility_gap`
  - one `runtime_error`
  - one `protocol_error`
- A first curated repo-local layer now exists under `rust/bolt_sqllogictest/fixtures/curated/`:
  - `baseline.slt` for stable pass/error coverage
  - `diagnostics.slt` for stable compatibility/runtime/protocol coverage
  - `diagnostics.known_failures.json` for deterministic repo-local known-failure metadata
- Known-failure metadata now exists as a minimal sidecar file:
  - `rust/bolt_sqllogictest/fixtures/smoke.known_failures.json`
- The current report keeps known-failure structure intentionally simple:
  - `expected_category`
  - `actual_category`
  - `matched`
  - `failure_reason` for runner-side issues such as spawn failure or invalid JSON contract
- The report now keeps the existing aggregate top-level shape and adds per-fixture visibility:
  - top-level `fixture`, `summary`, and `results` remain the machine-readable aggregate view
  - each case record now includes its source `fixture`
  - a new top-level `fixtures` array makes per-fixture summaries and result groups explicit
- Default tests do not require a real `bolt-cli` binary:
  - unit tests cover fixture parsing, sidecar loading, and invalid JSON reporting
  - an integration test drives the binary against a stub subprocess that exercises all current smoke cases
- The first landed CI workflow is intentionally repo-local:
  - workflow: `.github/workflows/pr-smoke.yml`
  - workflow name: `pr-smoke`
  - job name: `repo-local-smoke`
  - it runs only repo-local Python and Rust tests plus a stub-driven smoke-report generation step
  - it does not attempt to build the real `bolt-cli` binary, because hosted runners do not yet have a stable way to provision `bolt/main@local/dev`
- The current PR-smoke artifact layout is:
  - artifact name: `pr-smoke-sqllogictest-report`
  - uploaded file: `.ci-artifacts/sqllogictest-smoke-report.json`
  - source fixture: `rust/bolt_sqllogictest/fixtures/smoke.slt`
- A focused real smoke invocation path is now verified against the local `bolt-cli` binary using:
  - `cargo run --manifest-path rust/Cargo.toml -p bolt_sqllogictest --bin bolt_sqllogictest -- --bolt-cli ./_build/Release/_build/Release/cpp/bolt-cli --fixture rust/bolt_sqllogictest/fixtures/real_smoke.slt`
- The current real-binary smoke fixture is intentionally narrower than the stub fixture:
  - `SELECT 1`
  - one stable `compatibility_gap`
- Planner-side parse failures are not yet included in the real smoke fixture because the current `bolt-cli` path still escalates helper planning failures into an aborting process, which is a separate follow-up issue.

## Decision Log
- Keep sqllogictest outside the core C++ binary.
- Base known-failure handling on stable diagnostics instead of raw string matching.
- Keep CI wiring inside this stage so the gate remains visible and reviewable.

## Blockers
- The exact runner shape depends on the deterministic `02` output contract.
- Hosted CI still lacks a stable way to provision `bolt/main@local/dev`, so the first landed PR-smoke job is limited to repo-local checks and a stub-driven smoke report.
- Current upstream DataFusion sqllogictest scan shows why the strategy must become coverage-first:
  - `415` upstream `.slt` files
  - `3471` `statement ok`
  - `399` `statement error`
  - `94` other `statement` forms, currently dominated by `statement count`
  - `11230` `query` directives
- A coarse testcase-pattern scan on the current upstream corpus yields:
  - `query:basic` -> `10142` cases across `249` files
  - `query:rowsort` -> `1088` cases across `64` files
  - `statement:ok` -> `3471` cases across `165` files
  - `statement:error` -> `399` cases across `58` files
  - `statement:count` -> `94` cases across `18` files
- This ranking now drives Stage `04` priority, because it unlocks more runnable testcases faster than continuing to polish small bespoke features.

## Exit Criteria
- sqllogictest can be run repeatably through the CLI path.
- Known failures and skips use stable machine-readable reasons.
- CI reports failures clearly enough for regression triage.

## Remaining Work
### 04.0 Shift to coverage-first execution
- Adopt a fixed inner loop:
  - scan and rank testcase patterns
  - implement the next highest-value pattern
  - run a sample sweep
  - run a broader pattern-only sweep
  - record pass/fail deltas in history
  - move clearly unsupported patterns into TODO immediately
- Keep pattern states limited to:
  - `supported`
  - `pending`
  - `todo_optional_gap`
- Use file-level sqllogictest parallelism when running directories or corpora:
  - default worker count: `min(12, fixture_count, available_cpu)`
  - hard cap: `12`
  - preserve deterministic fixture ordering in merged reports

### 04.1 Expand fixture syntax beyond the first smoke case
- Extend the runner from the current narrow `statement ok` subset to the minimum useful sqllogictest surface.
- Support at least:
  - `statement ok`
  - `statement error`
- Keep the runner as a thin wrapper over the Stage `02` JSON/error contract.
Status:
- done for the minimum target
- next high-value syntax target is no longer another bespoke statement form; it is upstream `query` support

### 04.2 Build a repo-local smoke corpus
- Grow `rust/bolt_sqllogictest/fixtures/` from a single-file demo into a minimal reusable smoke corpus.
- Cover at least:
  - `SELECT 1`
  - a bad SQL case
  - one `compatibility_gap`
  - one `runtime_error`
  - one `protocol_error`
Status:
- done for the initial smoke corpus
- curated foundation landed:
  - `--fixture` can now target a directory
  - repo-local curated fixtures live in `rust/bolt_sqllogictest/fixtures/curated/`
  - aggregate JSON output now includes explicit per-fixture summaries
- next corpus objective:
  - import upstream-derived pattern samples rather than only repo-local handcrafted fixtures

### 04.3 Add known-failure metadata
- Introduce a minimal metadata format for expected failures and skips.
- Keep the first version machine-readable and deterministic.
- Reuse stable diagnostics instead of raw string matching.
Status:
- done for the first sidecar-based metadata slice
- next use:
  - attach stable reasons to `todo_optional_gap` testcase patterns that are deferred out of the active loop

### 04.4 Verify against a real `bolt-cli`
- Keep the existing stub-driven tests.
- Add a focused environment-level path that runs the runner against a real local `bolt-cli` binary.
- Record the exact smoke command and expected report shape in docs.
Status:
- done for the focused real-smoke path

### 04.5 Expand report schema
- Keep the JSON report machine-readable and stable.
- The stabilized summary schema now includes:
  - `total_cases`
  - `passed_cases`
  - `failed_cases`
  - `known_failure_cases`
  - `unexpected_failure_cases`
  - `category_counts` keyed by actual runner outcome:
    - `pass`
    - `frontend_gap`
    - `compatibility_gap`
    - `runtime_error`
    - `protocol_error`
    - `unknown_error`
- Keep the per-case schema stable:
  - `expected_category`
  - `actual_category`
  - `matched`
  - `known_failure`
  - `failure_reason`
- Runner-side failures such as spawn failure or invalid contract still surface through per-case `failure_reason` while preserving the Stage `02` CLI JSON/error contract boundary.
Status:
- done

### 04.6 Add CI entrypoints
- Stage the CI path in three layers:
  - PR smoke
  - optional medium
  - nightly
- Define job names and artifact layout in docs before wiring the first smoke job.
- The first required landing is the PR smoke entrypoint.
Status:
- in_progress
- first landing complete:
  - workflow: `.github/workflows/pr-smoke.yml`
  - job: `repo-local-smoke`
  - artifact: `pr-smoke-sqllogictest-report`
- still pending:
  - real-binary hosted CI once `bolt` provisioning is stable
  - optional medium coverage
  - nightly coverage

## Coverage-First References
- Active strategy: [Sqllogictest Coverage Drive](./sqllogictest-coverage-drive.md)
- Per-round results: [Testcase Coverage History](./testcase-coverage-history.md)
- Deferred unsupported patterns: [Testcase Pattern TODO](./testcase-pattern-todo.md)
