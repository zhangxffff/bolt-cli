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
| Changed Files | `rust/Cargo.toml`; `rust/bolt_sqllogictest/Cargo.toml`; `rust/bolt_sqllogictest/src/lib.rs`; `docs/roadmap/04-sqllogictest-and-ci.md` |
| Commands Run | `cargo test --manifest-path rust/Cargo.toml -p bolt_sqllogictest` |
| Verification Result | passed for the initial output-classification slice |
| Review Result | self-reviewed |
| Next Action | add the first runner wrapper around `bolt-cli`, then layer in corpus selection and known-failure metadata |

## Evidence And Verification
- Local DataFusion references:
  - `~/Workspace/datafusion/datafusion/sqllogictest/bin/sqllogictests.rs`
  - `~/Workspace/datafusion/datafusion/sqllogictest/src/engines/datafusion_engine/runner.rs`
  - `~/Workspace/datafusion/datafusion/sqllogictest/src/test_context.rs`
- The runner is expected to be a thin wrapper over the CLI contract, not a second embedded engine entrypoint.
- The first landed slice is a repo-local `rust/bolt_sqllogictest` crate that classifies current `bolt-cli` JSON output into machine-readable sqllogictest-facing buckets:
  - `Pass`
  - `FrontendGap`
  - `CompatibilityGap`
  - `RuntimeError`
  - `ProtocolError`
  - `UnknownError`
- This slice is intentionally limited to output parsing and contract classification; it does not yet execute `.slt` files.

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
