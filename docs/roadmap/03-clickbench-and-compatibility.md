# ClickBench And Compatibility

## Summary
Stage `03` lives entirely in this repo and turns the MVP query path into a benchmark-facing compatibility surface. ClickBench is the workload, but the core output is a reviewable compatibility ledger rather than a one-off benchmark script.

This stage starts only after `02` and runs in parallel with `04`.

## Scope Locked
- Keep a repo-local seed manifest for focused smoke coverage and add a full upstream scan mode for baseline generation.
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
| Changed Files | `benchmarks/clickbench/clickbench.py`; `benchmarks/clickbench/tests/test_clickbench.py`; `docs/roadmap/03-clickbench-and-compatibility.md` |
| Commands Run | `python3 -m unittest discover -s benchmarks/clickbench/tests -p 'test_*.py'`; `python3 -m unittest benchmarks.clickbench.tests.test_clickbench`; `python3 benchmarks/clickbench/clickbench.py list`; `python3 benchmarks/clickbench/clickbench.py --corpus-mode full --upstream-query-dir /home/zhangxffff/Workspace/datafusion/benchmarks/queries/clickbench/queries list`; `python3 benchmarks/clickbench/clickbench.py run --bolt-cli /home/zhangxffff/Workspace/bolt-cli/_build/Release/_build/Release/cpp/bolt-cli --dataset /home/zhangxffff/Workspace/ClickBench/spark-gluten/hits.parquet --all --output /tmp/clickbench-seed-ledger.json`; `python3 benchmarks/clickbench/clickbench.py --corpus-mode full --upstream-query-dir /home/zhangxffff/Workspace/datafusion/benchmarks/queries/clickbench/queries run --bolt-cli /home/zhangxffff/Workspace/bolt-cli/_build/Release/_build/Release/cpp/bolt-cli --dataset /home/zhangxffff/Workspace/ClickBench/spark-gluten/hits.parquet --all --output /tmp/clickbench-full-ledger.json`; `python3 benchmarks/clickbench/clickbench.py --corpus-mode full --upstream-query-dir /home/zhangxffff/Workspace/datafusion/benchmarks/queries/clickbench/queries run --bolt-cli /home/zhangxffff/Workspace/bolt-cli/_build/Release/_build/Release/cpp/bolt-cli --dataset /home/zhangxffff/Workspace/ClickBench/spark-gluten/hits.parquet --all --output /tmp/clickbench-full-ledger-stage036.json`; `git diff --check -- benchmarks/clickbench/clickbench.py benchmarks/clickbench/tests/test_clickbench.py docs/roadmap/03-clickbench-and-compatibility.md` |
| Verification Result | passed for the Stage `03.6` repair-priority extension: the full-ledger `summary` now keeps the existing bucket and diagnostic indexes while making the current repair queue explicit as `repair_priority` fronts for aggregate-driven `compatibility_gap` and `equal` / `not_equal` / `like` driven `runtime_gap` |
| Review Result | self-reviewed |
| Next Action | use `summary.repair_priority` from the full-corpus ledger to drive the post-Stage `03` burn-down order, starting with aggregate support and then the `equal` / `not_equal` / `like` filter runtime gaps |

## Evidence And Verification
- Local references:
  - `~/Workspace/ClickBench/datafusion/run.sh`
  - `~/Workspace/ClickBench/datafusion/benchmark.sh`
  - `~/Workspace/ClickBench/datafusion/create.sql`
  - `~/Workspace/datafusion/benchmarks/src/clickbench.rs`
- The stage consumes the shared Substrait diagnostics defined in this repo instead of inventing benchmark-only buckets.
- The harness now supports two corpus modes:
  - `seed`: load the repo-local manifest slice for focused smoke coverage
  - `full`: scan `/home/zhangxffff/Workspace/datafusion/benchmarks/queries/clickbench/queries` for `q0.sql` through `q42.sql`
- The runnable harness behavior now includes:
  - repo-local seed manifest metadata plus top-level corpus provenance for generated ledgers
  - a `WITH hits AS (...)` rewrite that keeps benchmark-specific setup out of the CLI core
  - stripping ClickBench-only comment directives such as `binary_as_string=true` inside the harness before invoking `bolt-cli`
  - command construction for `bolt-cli --format json --table hits_raw=...`
  - subprocess execution and machine-readable ledger output
- The active seed corpus remains:
  - `q0.sql` -> expected `compatibility_gap`
  - `q19.sql` -> expected `runtime_gap`
  - `q2.sql` -> expected `compatibility_gap`
- Verified against the local `hits.parquet` dataset:
  - seed mode still emits a 3-row ledger for `q0`, `q19`, and `q2`
  - full mode emits a 43-row ledger with top-level `corpus_mode`, `corpus_source`, `reference_commit`, `dataset`, `bolt_cli`, `generated_at`, and `results`
  - the refreshed full-ledger baseline remains `43` queries total with `38 compatibility_gap`, `5 runtime_gap`, and `0 pass`
  - the current full-corpus baseline is still dominated by `compatibility_gap` rows with `unsupported_rel.aggregate`, which is expected at the current Stage `02` validator/runtime boundary
  - the full-ledger `summary.repair_priority` front now records:
    - rank `1`: aggregate-driven `compatibility_gap` with diagnostic `unsupported_rel.aggregate` across query ids `0-18`, `20-22`, and `27-42` (`38` queries)
    - rank `2`: `equal` / `not_equal` / `like` driven `runtime_gap` across query ids `19`, `23`, `24`, `25`, and `26` (`5` queries total; split as `equal -> [19]`, `like -> [23]`, `not_equal -> [24, 25, 26]`)

## Decision Log
- Keep compatibility and benchmark work together so regressions are visible in one place.
- Keep benchmark-specific view setup in the harness and out of the CLI core.
- Drive the compatibility burn-down list from stable diagnostic codes, not free-form logs.
- Use a mixed seed slice instead of the first three ClickBench queries so the first ledger covers both validator-side and converter/runtime-side failures.
- Keep full-corpus provenance and run metadata at the ledger top level so baseline artifacts stay comparable across runs.

## Blockers
- Benchmark inputs and result schema depend on the stabilized `02` output contract.
- Full ClickBench fidelity still depends on helper-side Parquet option support if `binary_as_string=true` proves necessary for broader query coverage.
- The current `frontend_gap` bucket remains heuristic because the `02` JSON contract does not emit it explicitly.

## Exit Criteria
- ClickBench runs are repeatable through a local harness in this repo.
- Each tracked query has a stable status row and failure category.
- Compatibility deltas are captured in a reviewable form and a machine-readable artifact.

## Remaining Work
### 03.1 Freeze the ledger contract
- Write down the stable top-level and per-row JSON fields produced by the full-corpus harness.
- Treat bucket names and diagnostic-code semantics as a compatibility surface for later stages.
- Keep this scope in `benchmarks/clickbench/clickbench.py` and this roadmap doc.

### 03.2 Add burn-down summaries
- Extend the harness to emit stable aggregate summaries in addition to raw results.
- At minimum, summarize by bucket, by diagnostic code, and by query id.
- Make the summary sufficient to answer how many queries fall into each failure family without post-processing the raw ledger manually.

### 03.3 Record the current baseline in docs
- Capture the current `43`-query baseline in the roadmap and context docs.
- Lock the current known counts:
  - `38 compatibility_gap`
  - `5 runtime_gap`
  - `0 pass`
- Keep the baseline wording reviewable so future improvements can diff against it.

### 03.4 Decide whether helper table options are required
- Use the full ledger to decide whether ClickBench-specific Parquet options such as `binary_as_string=true` need to become helper request data.
- This is a decision task first, not an automatic implementation task.
- Record either `not needed yet` or `needed for broader fidelity`, plus the evidence.
Current decision:
- `needed for broader fidelity`, but not an immediate blocker
- the current `43`-query baseline still fails earlier on aggregate support and the known filter runtime gaps
- if implemented later, this should be a helper request-shape extension for per-table Parquet options, not a mechanism to pass ClickBench SQL comment directives through unchanged

### 03.5 Tighten `frontend_gap`
- Replace the current heuristic-only `frontend_gap` handling with a more explicit rule.
- At minimum, document the rule in code and docs so the bucket remains stable even before Stage `02` emits it explicitly.

### 03.6 Produce the repair-priority list
- Convert the current ledger into a concrete burn-down queue.
- Keep the first two repair fronts explicit:
  - aggregate-driven `compatibility_gap`
  - `equal` / `not_equal` / `like` driven `runtime_gap`
- Feed this queue into the post-Stage `03` implementation plan instead of relying on ad hoc query sampling.
Current baseline:
- `summary.repair_priority[0]` is the aggregate front with `38` queries and diagnostic `unsupported_rel.aggregate`.
- `summary.repair_priority[1]` is the runtime filter front with `5` queries split as `equal -> [19]`, `like -> [23]`, and `not_equal -> [24, 25, 26]`.
