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
| Status | in_progress |
| Owner | cli-compatibility |
| Write Scope | `docs/roadmap/03-clickbench-and-compatibility.md`; `benchmarks/clickbench/*` |
| Dependencies | `02`; parallel with `04` |
| Started At | 2026-03-24 UTC |
| Last Updated At | 2026-03-24 UTC |
| Completed At | TBD |
| Changed Files | `benchmarks/clickbench/__init__.py`; `benchmarks/clickbench/clickbench.py`; `benchmarks/clickbench/queries/manifest.json`; `benchmarks/clickbench/queries/q0.sql`; `benchmarks/clickbench/queries/q1.sql`; `benchmarks/clickbench/queries/q2.sql`; `benchmarks/clickbench/tests/__init__.py`; `benchmarks/clickbench/tests/test_clickbench.py`; `docs/roadmap/03-clickbench-and-compatibility.md` |
| Commands Run | `python3 -m unittest discover -s benchmarks/clickbench/tests -p 'test_*.py'`; `python3 benchmarks/clickbench/clickbench.py list`; `printf '%s\n' '{"status":"error","category":"compatibility_gap","planner":"datafusion-substrait"}' | python3 benchmarks/clickbench/clickbench.py classify`; `printf '%s\n' '{"status":"error","category":"protocol_error","planner":"bolt-cli"}' | python3 benchmarks/clickbench/clickbench.py classify` |
| Verification Result | passed for the current seed slice and classifier path |
| Review Result | self-reviewed |
| Next Action | expand the seed corpus and wire the harness to execute bolt-cli once the ledger schema is ready |

## Evidence And Verification
- Local references:
  - `~/Workspace/ClickBench/datafusion/run.sh`
  - `~/Workspace/ClickBench/datafusion/benchmark.sh`
  - `~/Workspace/datafusion/benchmarks/src/clickbench.rs`
- The stage consumes the shared Substrait diagnostics defined in this repo instead of inventing benchmark-only buckets.
- The first landed slice is a repo-local seed corpus of `q0.sql`, `q1.sql`, and `q2.sql` plus a manifest-driven Python classifier scaffold.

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
