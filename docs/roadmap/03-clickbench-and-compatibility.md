# ClickBench And Compatibility

## Summary
Stage `03` lives entirely in this repo and turns the MVP query path into a benchmark-facing compatibility surface. ClickBench is the workload, but the core output is a reviewable compatibility ledger rather than a one-off benchmark script.

This stage starts only after `02` and runs in parallel with `04`.

## Scope Locked
- Snapshot the ClickBench query corpus and benchmark metadata into this repo with upstream provenance.
- Build a local harness that prepares benchmark-specific setup, including `hits_raw -> hits`, without widening the CLI contract.
- Reuse shared diagnostics from [Substrait Compatibility Layer Plan](./substrait-compatibility-layer.md).
- Keep ClickBench independent from optional catalog work.

## Step Breakdown
1.1 Snapshot corpus, metadata, and dataset assumptions into this repo.
1.2 Build a repeatable harness local to this repo.
1.3 Run each query through the `02` path and classify failures into `frontend_gap`, `compatibility_gap`, `converter_gap`, or `runtime_gap`.
1.4 Emit a machine-readable ledger and timing report.
1.5 Keep the stage isolated so `04` can proceed in parallel.

## Execution Status
| Field | Value |
| --- | --- |
| Status | not_started |
| Owner | cli-compatibility |
| Write Scope | `docs/roadmap/03-clickbench-and-compatibility.md`; future `benchmarks/clickbench/*` |
| Dependencies | `02`; parallel with `04` |
| Started At | TBD |
| Last Updated At | 2026-03-24 UTC |
| Completed At | TBD |
| Changed Files | none yet |
| Commands Run | none yet |
| Verification Result | not run |
| Review Result | pending |
| Next Action | start only after `02` defines deterministic JSON output and shared diagnostics |

## Evidence And Verification
- Local references:
  - `~/Workspace/ClickBench/datafusion/run.sh`
  - `~/Workspace/ClickBench/datafusion/benchmark.sh`
  - `~/Workspace/datafusion/benchmarks/src/clickbench.rs`
- The stage consumes the shared Substrait diagnostics defined in this repo instead of inventing benchmark-only buckets.

## Decision Log
- Keep compatibility and benchmark work together so regressions are visible in one place.
- Keep benchmark-specific view setup in the harness and out of the CLI core.
- Drive the compatibility burn-down list from stable diagnostic codes, not free-form logs.

## Blockers
- Benchmark inputs and result schema depend on the stabilized `02` output contract.
- The repo-local corpus snapshot policy is not yet defined.

## Exit Criteria
- ClickBench runs are repeatable through a local harness in this repo.
- Each tracked query has a stable status row and failure category.
- Compatibility deltas are captured in a reviewable form and a machine-readable artifact.
