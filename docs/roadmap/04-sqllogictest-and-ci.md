# Sqllogictest And CI

## Summary
Stage `04` makes `sqllogictest` a first-class part of this repo and wires it into CI so functional coverage and regression detection are not optional extras.

This stage is intentionally parallel to `03` after `02` lands, but it owns the test harness and CI path, not benchmark compatibility.

## Scope Locked
- Build a sqllogictest runner around the stable Stage `02` CLI contract.
- Layer the corpus into smoke, curated upstream imports, and larger nightly coverage.
- Reuse stable diagnostic codes from [Substrait Compatibility Layer Plan](./substrait-compatibility-layer.md).
- Keep the runner outside the core C++ CLI implementation.

## Step Breakdown
1.1 Build a first-class sqllogictest runner around the Stage `02` JSON/error contract.
1.2 Define corpus sync, layering, and known-failure metadata.
1.3 Reuse shared diagnostics for unsupported plans, known failures, and skip reasons.
1.4 Emit machine-readable failure reports plus human summaries.
1.5 Wire PR, optional medium, and nightly CI entrypoints.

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
| Changed Files | `rust/bolt_sqllogictest/Cargo.toml`; `rust/bolt_sqllogictest/fixtures/smoke.slt`; `rust/bolt_sqllogictest/src/lib.rs`; `rust/bolt_sqllogictest/src/main.rs`; `rust/bolt_sqllogictest/tests/runner_cli.rs`; `docs/roadmap/04-sqllogictest-and-ci.md` |
| Commands Run | `cargo test --manifest-path rust/Cargo.toml -p bolt_sqllogictest`; `cargo run --manifest-path rust/Cargo.toml -p bolt_sqllogictest --bin bolt_sqllogictest -- --bolt-cli /tmp/.../fake-bolt-cli --fixture rust/bolt_sqllogictest/fixtures/smoke.slt` |
| Verification Result | passed for the minimal smoke-runner slice using a stubbed `bolt-cli` subprocess and the file-backed smoke fixture; real `bolt-cli` smoke invocation path documented separately for later environment-level checks |
| Review Result | self-reviewed |
| Next Action | expand fixture coverage beyond the first `statement ok` smoke case, then layer in known-failure metadata and CI entrypoints |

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
  - reads a tiny file-backed smoke fixture from `rust/bolt_sqllogictest/fixtures/smoke.slt`
  - supports a narrow `statement <expectation>` subset for now
  - invokes `bolt-cli --format json <sql>`
  - reuses `classify_cli_output` as the only JSON interpretation layer
  - prints a machine-readable JSON report with summary counts and per-case records
- The current report keeps known-failure structure intentionally simple:
  - `expected_category`
  - `actual_category`
  - `matched`
  - `failure_reason` for runner-side issues such as spawn failure or invalid JSON contract
- Default tests do not require a real `bolt-cli` binary:
  - unit tests cover fixture parsing and invalid JSON reporting
  - an integration test drives the new binary against a stub subprocess that emits Stage `02` JSON
- A focused real smoke invocation path is now defined for later environment-level checks:
  - `cargo run --manifest-path rust/Cargo.toml -p bolt_sqllogictest --bin bolt_sqllogictest -- --bolt-cli ./_build/Release/_build/Release/cpp/bolt-cli --fixture rust/bolt_sqllogictest/fixtures/smoke.slt`

## Decision Log
- Keep sqllogictest outside the core C++ binary.
- Base known-failure handling on stable diagnostics instead of raw string matching.
- Keep CI wiring inside this stage so the gate remains visible and reviewable.

## Blockers
- The exact runner shape depends on the deterministic `02` output contract.
- CI job naming and artifact layout still need to be aligned with the new repo.

## Exit Criteria
- sqllogictest can be run repeatably through the CLI path.
- Known failures and skips use stable machine-readable reasons.
- CI reports failures clearly enough for regression triage.
