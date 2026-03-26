# Final Stability Checkpoint 2026-03-26

This document records the current stable `bolt` + `bolt-cli` checkpoint, the
fresh DataFusion sqllogictest status, and the fresh ClickBench status.

## Stable References

### Bolt

- Recommended source checkpoint: `7c355c1`
- Worktree: `/home/zhangxffff/.config/superpowers/worktrees/bolt/clickbench-integration`
- Branch: `cb-integration-20260325`

This checkpoint includes the current ClickBench-directed Bolt fixes already
validated in the integration worktree:

- `ddac2ac` fix casted/residual read filters
- `bc15ba0` field-reference bounds check
- `37ad5cf` handle `LIKE` filters as residuals
- `fe5837f` read projection field remap
- `b1e494f` residual read filter fallback
- `be20efe` preserve row inputs in field references
- `7c355c1` fix cast on identity-mapped lazy inputs

### Bolt CLI Source

- Recommended source checkpoint: `a11dd52`
- Repo: `/home/zhangxffff/Workspace/bolt-cli`
- Branch: `master`

This source checkpoint adds the latest verified helper/rewrite fix for
ClickBench `q21/q22`:

- aggregate signature annotation now runs after aggregate arguments are
  materialized through projected reads
- typed aggregate names like `count:str` are normalized for aggregate lookup
- typed `COUNT(DISTINCT ...)` keeps `output_type = i64`

### Stable Binary

- Recommended binary worktree checkpoint: `b5ea5fa`
- Worktree: `/home/zhangxffff/.config/superpowers/worktrees/bolt-cli/stable-binary`
- Branch: `stable-binary-20260325`
- Binary:
  `/home/zhangxffff/.config/superpowers/worktrees/bolt-cli/stable-binary/_build/Release/_build/Release/cpp/bolt-cli`

## Smoke Validation

Validated against the stable binary:

```bash
./bolt-cli --format json 'SELECT 1'
./bolt-cli --format json --dump_substrait 'SELECT 1'
```

Both return `status:"ok"` and execute successfully.

Validated helper/rewrite regression tests:

```bash
cmake --build _build/Release/_build/Release --target bolt_cli_rewrite_test -- -j20
./_build/Release/_build/Release/cpp/tests/bolt_cli_rewrite_test \
  --gtest_filter='SubstraitPlanRewriterTest.assignsOutputTypeToDistinctCountWithTypedExtensionName:SubstraitPlanRewriterTest.annotatesAggregateSignatureAfterProjectedReadArgumentMaterialization:SubstraitPlanRewriterTest.infersAggregateOutputTypeFromReadProjection:SubstraitPlanRewriterTest.clickBenchQ9KeepsIntegralSumAndDoubleAvg:SubstraitPlanRewriterTest.clickBenchQ32KeepsIntegralSumAndDoubleAvg:SubstraitPlanRewriterTest.assignsAnchorAndPhaseToDistinctCount'
```

Result: `6/6` passed.

## DataFusion sqllogictest Status

Fresh command:

```bash
cd /home/zhangxffff/.config/superpowers/worktrees/bolt-cli/sqllogictest-loop-sidecar
cargo run --manifest-path rust/Cargo.toml -p bolt_sqllogictest --bin bolt_sqllogictest -- \
  --bolt-cli /home/zhangxffff/.config/superpowers/worktrees/bolt-cli/stable-binary/_build/Release/_build/Release/cpp/bolt-cli \
  --fixture rust/bolt_sqllogictest/fixtures/curated \
  --jobs 12 \
  > /tmp/sqllogictest-final-report.json
```

Fresh runner summary:

- `29905` total cases
- `12643` matched / passed
- `17262` failed
- `2` known-failure cases

Actual category totals:

- `12620` actual `pass`
- `10976` actual `frontend_gap`
- `5451` actual `runtime_error`
- `229` actual `compatibility_gap`
- `0` actual `protocol_error`
- `0` actual `unknown_error`

### Fine-Grained Failure Split

By `failure_reason`:

- `16061` `result_mismatch`
- `629` `invalid_json_contract`
- `572` `expectation_mismatch`

By `(failure_reason, actual_category)`:

- `8435` `result_mismatch + frontend_gap`
- `4973` `result_mismatch + runtime_error`
- `2424` `result_mismatch + pass`
- `629` `invalid_json_contract + <none>`
- `566` `expectation_mismatch + frontend_gap`
- `229` `result_mismatch + compatibility_gap`
- `6` `expectation_mismatch + pass`

### Heaviest Curated Fixture Families

By fixture basename:

- `1642` `query_basic_basic_array_full.slt`
- `1642` `query_basic_basic_array_sample.slt`
- `1034` `query_basic_basic_datetime_timestamps_full.slt`
- `1034` `query_basic_basic_datetime_timestamps_sample.slt`
- `1010` `query_rowsort_rowsort_array_full.slt`
- `1010` `query_rowsort_rowsort_array_sample.slt`
- `695` `query_basic_basic_aggregate_full.slt`
- `695` `query_basic_basic_aggregate_sample.slt`
- `634` `query_rowsort_rowsort_datetime_timestamps_full.slt`
- `634` `query_rowsort_rowsort_datetime_timestamps_sample.slt`

### Interpretation

- The current sqllogictest corpus is heavily expanded by accumulated loop
  fixtures, so these numbers are a curated regression corpus status, not a
  unique-upstream-case denominator.
- The largest failure mass remains planner/front-end and runner-result mismatch,
  not protocol failure.
- `invalid_json_contract` remains a distinct residual bucket and should be kept
  separate from normal runtime/planner failures.

## ClickBench Status

Fresh command:

```bash
cd /home/zhangxffff/Workspace/bolt-cli
python3 benchmarks/clickbench/clickbench.py \
  --corpus-mode full \
  --upstream-query-dir /home/zhangxffff/Workspace/datafusion/benchmarks/queries/clickbench/queries \
  run \
  --bolt-cli /home/zhangxffff/.config/superpowers/worktrees/bolt-cli/stable-binary/_build/Release/_build/Release/cpp/bolt-cli \
  --dataset /home/zhangxffff/Workspace/ClickBench/spark-gluten/hits.parquet \
  --all \
  --timeout-seconds 60 \
  --output /tmp/clickbench-final-ledger.json
```

Fresh summary:

- `43` total queries
- `27` pass
- `13` runtime_gap
- `3` converter_gap
- `0` timeout at `60s`

Pass queries:

- `q0,q1,q4,q5,q7,q8,q10,q11,q12,q13,q14,q15,q16,q17,q19,q20,q21,q23,q24,q25,q26,q29,q30,q31,q33,q34,q35`

### Fine-Grained Failure Families

#### Runtime Gap

1. `missing_column_id`
- count: `7`
- queries: `q2,q3,q9,q18,q27,q28,q32`
- signature:
  `Reason: Missing the column with id '<n>'`
- likely area:
  `bolt/substrait/SubstraitToBoltExpr.cpp`

2. `parse_type_unsupported`
- count: `3`
- queries: `q22,q40,q42`
- signature:
  `Reason: Parsing for Substrait type not supported`
- likely area:
  `bolt/substrait/SubstraitParser.cpp`

3. `unsupported type conversion from INTEGER to DATE`
- count: `3`
- queries: `q38,q39,q41`
- signature:
  `Reason: unsupported type conversion from INTEGER to DATE`
- likely area:
  cast/type coercion on projected or grouped expressions

#### Converter Gap

4. `bolt-cli exited with code -11`
- count: `3`
- queries: `q6,q36,q37`
- signature:
  converter path exits with `-11`
- current status:
  still unresolved after the identity-mapped lazy cast fix; needs a deeper
  minimal repro

### ClickBench Delta From Previous Baseline

The previous stable user-facing baseline was:

- `23 pass`
- `14 runtime_gap`
- `3 converter_gap`
- `3 timeout`

Current fresh baseline is:

- `27 pass`
- `13 runtime_gap`
- `3 converter_gap`
- `0 timeout`

Notable advances:

- `q0` moved from timeout to pass
- `q21` moved from runtime_gap to pass
- `q23` moved from timeout/like-family residual to pass
- `q29` moved from timeout to pass

## Recommended Next Work

### ClickBench

1. Resolve `missing_column_id` family:
   `q2,q3,q9,q18,q27,q28,q32`
2. Resolve `parse_type_unsupported` family:
   `q22,q40,q42`
3. Resolve `INTEGER -> DATE` conversion family:
   `q38,q39,q41`
4. Triage the remaining converter crashes:
   `q6,q36,q37`

### DataFusion sqllogictest

1. Keep the sidecar loop on the stable binary.
2. Repair the global snapshot gate so fresh whole-curated snapshots do not wedge.
3. Attack the biggest failure combinations first:
   - `result_mismatch + frontend_gap`
   - `result_mismatch + runtime_error`
   - `invalid_json_contract`

## Notes

- The main `bolt` worktree at `/home/zhangxffff/Workspace/bolt` remains a dirty
  development tree and should not be treated as the stable checkpoint.
- The stable Bolt source reference for this checkpoint is the clean integration
  worktree at commit `7c355c1`.
- The main `bolt-cli` worktree also contains unrelated local artifacts and
  sidecar loop changes. The stable source reference for helper/rewrite behavior
  is `a11dd52`, and the stable deliverable binary reference is `b5ea5fa`.
