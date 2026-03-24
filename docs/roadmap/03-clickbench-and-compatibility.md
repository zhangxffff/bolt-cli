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
| Changed Files | `benchmarks/clickbench/clickbench.py`; `benchmarks/clickbench/queries/manifest.json`; `benchmarks/clickbench/queries/q0.sql`; `benchmarks/clickbench/queries/q2.sql`; `benchmarks/clickbench/queries/q19.sql`; `benchmarks/clickbench/tests/test_clickbench.py`; `docs/roadmap/03-clickbench-and-compatibility.md` |
| Commands Run | `python3 -m unittest discover -s benchmarks/clickbench/tests -p 'test_*.py'`; `python3 benchmarks/clickbench/clickbench.py list`; `python3 benchmarks/clickbench/clickbench.py run --bolt-cli ./_build/Release/_build/Release/cpp/bolt-cli --dataset /home/zhangxffff/Workspace/ClickBench/spark-gluten/hits.parquet --all --output /tmp/clickbench-ledger.json`; `python3 -m json.tool /tmp/clickbench-ledger.json` |
| Verification Result | passed for the first runnable harness slice: the repo-local seed corpus rewrites benchmark setup into one-shot SQL, executes through `bolt-cli`, and emits a machine-readable ledger with stable bucket classification |
| Review Result | self-reviewed |
| Next Action | expand the corpus beyond the seed slice and decide whether ClickBench-specific table options such as `binary_as_string=true` need to become helper request data |

## Evidence And Verification
- Local references:
  - `~/Workspace/ClickBench/datafusion/run.sh`
  - `~/Workspace/ClickBench/datafusion/benchmark.sh`
  - `~/Workspace/ClickBench/datafusion/create.sql`
  - `~/Workspace/datafusion/benchmarks/src/clickbench.rs`
- The stage consumes the shared Substrait diagnostics defined in this repo instead of inventing benchmark-only buckets.
- The first runnable harness slice now includes:
  - repo-local seed manifest metadata
  - a `WITH hits AS (...)` rewrite that keeps benchmark-specific setup out of the CLI core
  - command construction for `bolt-cli --format json --table hits_raw=...`
  - subprocess execution and machine-readable ledger output
- The active seed corpus is now:
  - `q0.sql` -> expected `compatibility_gap`
  - `q19.sql` -> expected `runtime_gap`
  - `q2.sql` -> expected `compatibility_gap`
- Verified ledger buckets against the local `hits.parquet` dataset:
  - `count_all_hits` -> `compatibility_gap` with `unsupported_rel.aggregate`
  - `point_lookup_user` -> `runtime_gap` with `Substrait conversion not supported for filter name 'equal'`
  - `aggregate_hits` -> `compatibility_gap` with `unsupported_rel.aggregate`

## Decision Log
- Keep compatibility and benchmark work together so regressions are visible in one place.
- Keep benchmark-specific view setup in the harness and out of the CLI core.
- Drive the compatibility burn-down list from stable diagnostic codes, not free-form logs.
- Use a mixed seed slice instead of the first three ClickBench queries so the first ledger covers both validator-side and converter/runtime-side failures.

## Blockers
- Benchmark inputs and result schema depend on the stabilized `02` output contract.
- Full ClickBench fidelity still depends on helper-side Parquet option support if `binary_as_string=true` proves necessary for broader query coverage.
- The current `frontend_gap` bucket remains heuristic because the `02` JSON contract does not emit it explicitly.

## Exit Criteria
- ClickBench runs are repeatable through a local harness in this repo.
- Each tracked query has a stable status row and failure category.
- Compatibility deltas are captured in a reviewable form and a machine-readable artifact.
