# Current Context Snapshot

Captured at: 2026-03-24 UTC

## Summary
- Primary implementation repo: `~/Workspace/bolt-cli`
- Engine and Conan provider repo: `~/Workspace/bolt`
- Long-form archive for the March 2026 effort:
  [`2026-03-complete-history-and-status.md`](/home/zhangxffff/Workspace/bolt-cli/docs/roadmap/2026-03-complete-history-and-status.md)
- The DataFusion-to-Bolt-compatible Substrait rewrite/lowering layer belongs in `bolt-cli`, not in `bolt`.
- If a rewritten plan is still unsupported by canonical `bolt`, that gap should be recorded as optional follow-up support instead of widening the mainline contract silently.
- The latest refreshed ClickBench integration baseline is `23 pass`, `14 runtime_gap`, `3 converter_gap`, and `3 timeout`.
- The ClickBench harness now supports explicit per-query timeout classification via `--timeout-seconds`; `q0`, `q23`, and `q29` currently exceed `60s` and are tracked as `timeout`, not generic runtime failures.
- Stage `02` is closed as a Parquet-only MVP.
- Stage `03A` is implemented locally: the ClickBench harness now supports both seed and full-corpus baseline generation.
- Stage `03.6` is implemented locally: the ClickBench ledger now exposes a stable `repair_priority` queue that makes the aggregate and filter repair fronts explicit.
- Stage `03` contract freeze is implemented locally: the ledger top-level/per-row schema and the `frontend_gap` rule are now explicit in code and roadmap docs.
- Stage `04A` is implemented locally: `bolt_sqllogictest` now has a tiny runner binary, a file-backed smoke fixture, and a machine-readable JSON report.
- Stage `04.5` is implemented locally: the sqllogictest report schema now includes `known_failure_cases`, `unexpected_failure_cases`, and stable `category_counts`.
- Stage `04` curated corpus foundation is implemented locally: `--fixture` can now target a directory and the repo-local curated layer lives under `rust/bolt_sqllogictest/fixtures/curated/`.
- Stage `04.6` is implemented locally for the first repo-local PR smoke gate: `.github/workflows/pr-smoke.yml` runs the Python and Rust smoke tests and uploads a stub-driven sqllogictest report artifact.
- Stage `04` is now explicitly switching from feature-first to coverage-first execution, with dedicated strategy, history, and TODO docs under `docs/roadmap/`.
- Coverage-first Round `001` is now running against upstream-derived `query:basic` fixtures, with the first real baseline recorded under `.artifacts/coverage/001/summary.json`.
- Coverage-first Round `002` now pivots to the high-yield `spark:string:substring` sub-slice of `query:basic`, with a second baseline recorded under `.artifacts/coverage/002/summary.json`.
- Coverage-first Round `003` now pivots to the setup-free `spark:string:length_family` sub-slice of `query:basic`, with a third baseline recorded under `.artifacts/coverage/003/summary.json`.
- Coverage-first Round `004` now pivots to the setup-free `spark:string:concat` sub-slice of `query:basic`, with a fourth baseline recorded under `.artifacts/coverage/004/summary.json`.
- Coverage-first Round `005` now pivots to the setup-free `spark:string:ascii` sub-slice of `query:basic`, with a fifth baseline recorded under `.artifacts/coverage/005/summary.json`.
- Coverage-first Round `006` now pivots to the setup-free `spark:array:array_repeat` sub-slice of `query:basic`, with a sixth baseline recorded under `.artifacts/coverage/006/summary.json` and a second three-round snapshot recorded under `.artifacts/coverage/snapshots/006/global-summary.json`.
- Coverage-first Round `007` now pivots to the setup-free `spark:bitwise_family` sub-slice of `query:basic`, with a seventh baseline recorded under `.artifacts/coverage/007/summary.json`.
- Coverage-first Round `008` now pivots to the setup-free `pg_compat:boolean_type_coercion` sub-slice of `query:basic`, with an eighth baseline recorded under `.artifacts/coverage/008/summary.json`.
- Coverage-first Round `009` now pivots to the setup-free filtered `pg_compat:types` sub-slice of `query:basic`, with a ninth baseline recorded under `.artifacts/coverage/009/summary.json` and a third three-round snapshot recorded under `.artifacts/coverage/snapshots/009/global-summary.json`.
- Coverage-first Round `010` now pivots to the setup-free `spark:math:rint` sub-slice of `query:basic`, with a tenth baseline recorded under `.artifacts/coverage/010/summary.json`.
- Coverage-first Round `011` now pivots to the setup-free `spark:math:width_bucket` sub-slice of `query:basic`, with an eleventh baseline recorded under `.artifacts/coverage/011/summary.json`.
- Coverage-first Round `012` now pivots to the setup-free `spark:hash:crc32` sub-slice of `query:basic`, with a twelfth baseline recorded under `.artifacts/coverage/012/summary.json` and a fourth three-round snapshot recorded under `.artifacts/coverage/snapshots/012/global-summary.json`.
- Coverage-first Round `013` now pivots to the setup-free `spark:predicate:like` sub-slice of `query:basic`, with a thirteenth baseline recorded under `.artifacts/coverage/013/summary.json`.
- Coverage-first Round `014` now pivots to the setup-free `spark:hash:sha1` sub-slice of `query:basic`, with a fourteenth baseline recorded under `.artifacts/coverage/014/summary.json`.
- Coverage-first Round `015` now pivots to the setup-free `spark:predicate:ilike` sub-slice of `query:basic`, with a fifteenth baseline recorded under `.artifacts/coverage/015/summary.json` and a fifth three-round snapshot recorded under `.artifacts/coverage/snapshots/015/global-summary.json`.
- Coverage-first Round `016` now pivots to the setup-free `spark:url:try_url_decode` sub-slice of `query:basic`, with a sixteenth baseline recorded under `.artifacts/coverage/016/summary.json`.
- Coverage-first Round `017` now pivots to the setup-free `spark:hash:sha` sub-slice of `query:basic`, with a seventeenth baseline recorded under `.artifacts/coverage/017/summary.json`.
- Coverage-first Round `018` now pivots to the setup-free `spark:string:elt` sub-slice of `query:basic`, with an eighteenth baseline recorded under `.artifacts/coverage/018/summary.json` and a sixth three-round snapshot recorded under `.artifacts/coverage/snapshots/018/global-summary.json`.
- Coverage-first Round `019` now pivots to the high-yield partial-pass `spark:array:array_contains` slice of `query:basic`, with a nineteenth baseline recorded under `.artifacts/coverage/019/summary.json`.
- Coverage-first Round `020` now pivots to the high-yield partial-pass `spark:array:array` slice of `query:basic`, with a twentieth baseline recorded under `.artifacts/coverage/020/summary.json`.
- Coverage-first Round `021` now pivots to the setup-free `spark:string:space` sub-slice of `query:basic`, with a twenty-first baseline recorded under `.artifacts/coverage/021/summary.json` and a seventh three-round snapshot recorded under `.artifacts/coverage/snapshots/021/global-summary.json`.
- Coverage-first Round `022` now pivots to the high-yield partial-pass `spark:hash:sha2` slice of `query:basic`, with a twenty-second baseline recorded under `.artifacts/coverage/022/summary.json`.
- Coverage-first Round `023` now pivots to the setup-free `spark:datetime:clock_extractors` slice of `query:basic`, with a twenty-third baseline recorded under `.artifacts/coverage/023/summary.json`.
- Coverage-first Round `024` now pivots to the high-yield partial-pass `spark:datetime:date_arithmetic` slice of `query:basic`, with a twenty-fourth baseline recorded under `.artifacts/coverage/024/summary.json` and an eighth three-round snapshot recorded under `.artifacts/coverage/snapshots/024/global-summary.json`.
- Coverage-first Round `025` now pivots to the setup-free `spark:string:small_scalar_family` slice of `query:basic`, with a twenty-fifth baseline recorded under `.artifacts/coverage/025/summary.json`.
- Coverage-first Round `026` now pivots to the setup-free `spark:url:url_encode` slice of `query:basic`, with a twenty-sixth baseline recorded under `.artifacts/coverage/026/summary.json`.
- Coverage-first Round `027` now pivots to the setup-free `spark:math:expm1` slice of `query:basic`, with a twenty-seventh baseline recorded under `.artifacts/coverage/027/summary.json` and a ninth three-round snapshot recorded under `.artifacts/coverage/snapshots/027/global-summary.json`.
- Coverage-first Round `028` now pivots to the high-yield partial-pass `spark:bitmap:bitmap_count` slice of `query:basic`, with a twenty-eighth baseline recorded under `.artifacts/coverage/028/summary.json`.
- Coverage-first Round `029` now pivots to the setup-free `spark:math:sec` slice of `query:basic`, with a twenty-ninth baseline recorded under `.artifacts/coverage/029/summary.json`.
- Coverage-first Round `030` now pivots to the zero-gain `spark:aggregate:avg` slice of `query:basic`, with a thirtieth baseline recorded under `.artifacts/coverage/030/summary.json` and a tenth three-round snapshot recorded under `.artifacts/coverage/snapshots/030/global-summary.json`.
- The active coverage-first loop now stops at Round `030` because that round added `0` new passing cases; the next work should start from the aggregate rewrite/TODO queue rather than continuing the same pass-growth loop.
- `bolt` also has a local `INV-B` filter-conversion patch for `equal`, `not_equal`, and `like`, but environment-level verification is still blocked by unrelated baseline build failures.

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
  - seed harness slice was committed in `1df1bd6`
  - local full-corpus baseline generator is now implemented and verified
  - repair-priority summary is now implemented locally
  - ledger contract freeze and explicit `frontend_gap` rule are now implemented locally
- `04`: in progress
  - local smoke runner binary is now implemented and verified
  - report schema stabilization is now implemented locally
  - curated corpus foundation is now implemented locally
  - first repo-local PR-smoke workflow is now implemented locally
  - current Round `001` broad baseline: `60` cases, `5` runnable, `3` passing, `57` failing
  - current Round `002` broad baseline: `22` cases, `22` runnable, `15` passing, `7` failing
  - current Round `003` broad baseline: `8` cases, `8` runnable, `8` passing, `0` failing
  - first three-round global snapshot: `32` cases, `32` runnable, `25` passing, `7` failing
  - current Round `004` broad baseline: `10` cases, `10` runnable, `6` passing, `4` failing
  - current Round `005` broad baseline: `6` cases, `6` runnable, `4` passing, `2` failing
  - current Round `006` broad baseline: `14` cases, `14` runnable, `6` passing, `8` failing
  - second three-round global snapshot: `62` cases, `62` runnable, `41` passing, `21` failing
  - current Round `007` broad baseline: `172` cases, `172` runnable, `143` passing, `29` failing
  - current Round `008` broad baseline: `7` cases, `7` runnable, `4` passing, `3` failing
  - current Round `009` broad baseline: `20` cases, `20` runnable, `11` passing, `9` failing
  - third three-round global snapshot: `109` cases, `109` runnable, `76` passing, `33` failing
  - current Round `010` broad baseline: `18` cases, `18` runnable, `18` passing, `0` failing
  - current Round `011` broad baseline: `17` cases, `17` runnable, `17` passing, `0` failing
  - current Round `012` broad baseline: `12` cases, `12` runnable, `12` passing, `0` failing
  - current Round `013` broad baseline: `12` cases, `12` runnable, `12` passing, `0` failing
  - current Round `014` broad baseline: `11` cases, `11` runnable, `11` passing, `0` failing
  - current Round `015` broad baseline: `10` cases, `10` runnable, `10` passing, `0` failing
  - current Round `016` broad baseline: `9` cases, `9` runnable, `9` passing, `0` failing
  - current Round `017` broad baseline: `8` cases, `8` runnable, `8` passing, `0` failing
  - current Round `018` broad baseline: `7` cases, `7` runnable, `7` passing, `0` failing
  - current Round `019` broad baseline: `17` cases, `17` runnable, `11` passing, `6` failing
  - current Round `020` broad baseline: `13` cases, `13` runnable, `8` passing, `5` failing
  - current Round `021` broad baseline: `5` cases, `5` runnable, `5` passing, `0` failing
  - current Round `022` broad baseline: `19` cases, `19` runnable, `6` passing, `13` failing
  - current Round `023` broad baseline: `12` cases, `12` runnable, `12` passing, `0` failing
  - current Round `024` broad baseline: `28` cases, `28` runnable, `12` passing, `16` failing
  - current Round `025` broad baseline: `6` cases, `6` runnable, `5` passing, `1` failing
  - current Round `026` broad baseline: `3` cases, `3` runnable, `3` passing, `0` failing
  - current Round `027` broad baseline: `4` cases, `4` runnable, `3` passing, `1` failing
  - current Round `028` broad baseline: `11` cases, `11` runnable, `3` passing, `8` failing
  - current Round `029` broad baseline: `3` cases, `3` runnable, `1` passing, `2` failing
  - current Round `030` broad baseline: `6` cases, `6` runnable, `0` passing, `6` failing
  - fourth three-round global snapshot: `156` cases, `156` runnable, `123` passing, `33` failing
  - fifth three-round global snapshot: `189` cases, `189` runnable, `156` passing, `33` failing
  - sixth three-round global snapshot: `213` cases, `213` runnable, `180` passing, `33` failing
  - seventh three-round global snapshot: `248` cases, `248` runnable, `204` passing, `44` failing
  - eighth three-round global snapshot: `478` cases, `478` runnable, `377` passing, `101` failing
  - ninth three-round global snapshot: `504` cases, `504` runnable, `399` passing, `105` failing
  - tenth three-round global snapshot: `543` cases, `543` runnable, `407` passing, `136` failing
  - full post-loop sweep now matches snapshot `030` coverage and leaves the active loop stopped on a zero-gain round

## Recent Commits
### `bolt-cli`
- `478f954` `test: record coverage round 030 zero-gain stop`
- `c2569cd` `feat: coverage round 029 support query:basic (+1 pass, +3 runnable)`
- `366c5ba` `feat: coverage round 028 support query:basic (+3 pass, +11 runnable)`
- `43a31a8` `feat: coverage round 027 support query:basic (+3 pass, +4 runnable)`
- `0d7671d` `feat: coverage round 026 support query:basic (+3 pass, +3 runnable)`
- `bbdd030` `feat: coverage round 025 support query:basic (+5 pass, +6 runnable)`
- `b99826b` `feat: coverage round 024 support query:basic (+12 pass, +28 runnable)`

### `bolt`
- `9ffc605` `build: expose substrait support for external cli consumer`
- `f75115f` `build: fix bolt editable conan layout for external consumers`

## Verified State
These commands passed against `~/Workspace/bolt-cli` after the latest local changes:

```bash
cd /home/zhangxffff/Workspace/bolt-cli && python3 -m unittest discover -s benchmarks/clickbench/tests -p 'test_*.py'
cd /home/zhangxffff/Workspace/bolt-cli && cargo test --manifest-path rust/Cargo.toml -p bolt_sqllogictest
cd /home/zhangxffff/Workspace/bolt-cli && python3 -m unittest benchmarks.clickbench.tests.test_clickbench
cd /home/zhangxffff/Workspace/bolt-cli && cargo test --manifest-path rust/Cargo.toml -p bolt_sqllogictest
cd /home/zhangxffff/Workspace/bolt-cli && python3 -m unittest benchmarks.clickbench.tests.test_clickbench
cd /home/zhangxffff/Workspace/bolt-cli && python3 benchmarks/clickbench/clickbench.py run --bolt-cli ./_build/Release/_build/Release/cpp/bolt-cli --dataset /home/zhangxffff/Workspace/ClickBench/spark-gluten/hits.parquet --all --output /tmp/clickbench-seed-ledger.json
cd /home/zhangxffff/Workspace/bolt-cli && python3 benchmarks/clickbench/clickbench.py --corpus-mode full --upstream-query-dir /home/zhangxffff/Workspace/datafusion/benchmarks/queries/clickbench/queries run --bolt-cli ./_build/Release/_build/Release/cpp/bolt-cli --dataset /home/zhangxffff/Workspace/ClickBench/spark-gluten/hits.parquet --all --output /tmp/clickbench-full-ledger.json
cd /home/zhangxffff/Workspace/bolt-cli && cmake --build _build/Release/_build/Release --target bolt_cli -- -j2
cd /home/zhangxffff/Workspace/bolt-cli && python3 benchmarks/clickbench/clickbench.py --corpus-mode full --upstream-query-dir /home/zhangxffff/Workspace/datafusion/benchmarks/queries/clickbench/queries run --bolt-cli ./_build/Release/_build/Release/cpp/bolt-cli --dataset /home/zhangxffff/Workspace/ClickBench/spark-gluten/hits.parquet --all --output /tmp/clickbench-full-ledger-post-filter.json
cd /home/zhangxffff/Workspace/bolt-cli && cargo run --manifest-path rust/Cargo.toml -p bolt_sqllogictest --bin bolt_sqllogictest -- --bolt-cli /tmp/fake-bolt-cli.sh --fixture rust/bolt_sqllogictest/fixtures/smoke.slt > .ci-artifacts/sqllogictest-smoke-report.json
git -C /home/zhangxffff/Workspace/bolt-cli diff --check -- benchmarks/clickbench/clickbench.py benchmarks/clickbench/tests/test_clickbench.py docs/roadmap/03-clickbench-and-compatibility.md docs/roadmap/04-sqllogictest-and-ci.md rust/bolt_sqllogictest/src/lib.rs rust/bolt_sqllogictest/src/main.rs rust/bolt_sqllogictest/tests/runner_cli.rs rust/bolt_sqllogictest/fixtures/smoke.slt docs/roadmap/current-context.md
git -C /home/zhangxffff/Workspace/bolt diff --check -- bolt/substrait/SubstraitToBoltPlan.cpp bolt/substrait/tests/CMakeLists.txt bolt/substrait/tests/ReadRelFilterConversionTest.cpp
```

## What Exists Now
### Stage `03`
- `benchmarks/clickbench/clickbench.py`
  - still supports the repo-local seed manifest flow
  - now also supports `--corpus-mode full --upstream-query-dir ...`
  - now freezes the top-level ledger contract to:
    - `bolt_cli`
    - `corpus_mode`
    - `corpus_source`
    - `dataset`
    - `generated_at`
    - `query_count`
    - `reference_commit`
    - `summary`
    - `results`
  - now freezes the per-row contract to:
    - `query_id`
    - `name`
    - `sql_file`
    - `bucket`
    - `status`
    - `category`
    - `planner`
    - `exit_code`
    - `duration_ms`
    - `dataset`
    - `rewritten_sql`
    - `diagnostics`
    - `message`
  - rewrites `hits_raw -> hits` setup into one-shot SQL with `WITH hits AS (...)`
  - strips ClickBench-only comment directives before invoking `bolt-cli`
  - builds `bolt-cli --format json --table hits_raw=...` commands
  - executes the CLI and writes a machine-readable ledger
  - emits top-level run metadata including:
    - `corpus_mode`
    - `corpus_source`
    - `reference_commit`
    - `dataset`
    - `bolt_cli`
    - `generated_at`
- Active seed corpus:
  - `q0`
  - `q19`
  - `q2`
- Verified full-corpus baseline:
  - total queries: `43`
  - latest completed ledger artifact: `.artifacts/clickbench/fresh-full-ledger-20260325-044951-parallel.json`
  - latest refreshed per-query integration baseline:
    - `23 pass`
    - `14 runtime_gap`
    - `3 converter_gap`
    - `3 timeout`
  - current passing queries:
    - `q1`, `q4`, `q5`, `q7`, `q8`, `q10`, `q11`, `q12`, `q13`, `q14`, `q15`, `q16`, `q17`, `q19`, `q20`, `q24`, `q25`, `q26`, `q30`, `q31`, `q33`, `q34`, `q35`
  - current residual families:
    - `timeout`: `q0`, `q23`, `q29`
    - `converter_gap`: `q6`, `q36`, `q37`
    - `runtime_gap`: `q2`, `q3`, `q9`, `q18`, `q21`, `q22`, `q27`, `q28`, `q32`, `q38`, `q39`, `q40`, `q41`, `q42`
  - current next ClickBench priorities:
    - timeout family first
    - then converter crash family
    - then grouped runtime residuals
  - explicit `frontend_gap` rule:
    - preserve `category=frontend_gap` when emitted directly
    - otherwise infer `frontend_gap` only when `status=error`, `planner=datafusion-substrait`, `category` is absent, and `message` starts with `failed to plan SQL `
    - all other uncategorized errors fall back to `converter_gap`

### Stage `04`
- `rust/bolt_sqllogictest/`
  - existing JSON classification library remains the single interpretation layer
  - new `src/main.rs` provides a tiny runner binary
  - new `fixtures/smoke.slt` provides one file-backed smoke case
  - new `tests/runner_cli.rs` validates the binary with a stub `bolt-cli`
  - new `.github/workflows/pr-smoke.yml` provides the first repo-local PR smoke gate
  - new `fixtures/curated/` provides the first repo-local curated layer
- Current runner behavior:
  - accepts `--bolt-cli <path> --fixture <path>`
  - `--fixture` now also accepts a fixture directory with direct `.slt` children in sorted order
  - supports a tiny `statement <expectation>` fixture subset
  - runs `bolt-cli --format json <sql>`
  - prints a machine-readable JSON report with summary + per-case records
  - report `summary` now also includes:
    - `known_failure_cases`
    - `unexpected_failure_cases`
    - `category_counts`
  - uploads the stub-driven smoke report as `pr-smoke-sqllogictest-report` in the first PR workflow
  - adds top-level `fixtures` so per-fixture summaries remain visible during directory runs
- Planned CI layering after the first repo-local gate:
  - `pr-smoke`
    - current state: landed
    - scope: repo-local Python and Rust tests plus stub-driven sqllogictest smoke report
    - artifact: `pr-smoke-sqllogictest-report`
  - `optional-medium`
    - current state: design only
    - intended scope: curated sqllogictest imports plus richer smoke coverage, still without requiring a hosted real `bolt-cli` build
    - likely artifacts: medium sqllogictest JSON report and curated known-failure summary
  - `nightly-full`
    - current state: blocked on stable `bolt` provisioning for hosted runners
    - intended scope: real-binary sqllogictest plus larger ClickBench/corpus coverage
    - likely artifacts: full sqllogictest report, ClickBench ledger, and summary markdown

### `bolt` INV-B
- Local changes exist in:
  - `bolt/substrait/SubstraitToBoltPlan.cpp`
  - `bolt/substrait/tests/CMakeLists.txt`
  - `bolt/substrait/tests/ReadRelFilterConversionTest.cpp`
- Intended effect:
  - stop forcing `ReadRel.filter` through the narrow `toBoltFilter` path
  - preserve the expression as `remainingFilter`
  - allow existing Hive filter extraction / remaining-filter execution to cover `equal`, `not_equal`, and `like`
- Current blocker:
  - building `bolt_engine` is blocked by unrelated baseline compile failures in common/base code, so the patch is not yet environment-verified

## Current Loop State In `bolt-cli`
- The coverage-first sqllogictest loop resumed after the previous zero-gain stop by widening the runner contract:
  - `statement error ...` now accepts trailing message text
  - `query error ...` now accepts trailing message text
  - `query ... rowsort` is now supported, including deterministic row-order-insensitive comparison
  - fixture directory resolution is now recursive, so global snapshots include `round_*` subdirectories
- Rounds `031-044` completed on top of the prior `query:basic` campaign:
  - `031`: `query:rowsort:array` `+275` pass / `+1316` runnable
  - `032`: `query:rowsort:expr` `+248` pass / `+410` runnable
  - `033`: `query:rowsort:functions` `+140` pass / `+223` runnable
  - `034`: `query:rowsort:datetime:timestamps` `+134` pass / `+815` runnable
  - `035`: `query:rowsort:scalar` `+114` pass / `+306` runnable
  - `036`: `query:rowsort:decimal` `+31` pass / `+156` runnable
  - `037`: `query:rowsort:math` `+18` pass / `+138` runnable
  - `038`: `query:rowsort:coalesce` `+15` pass / `+60` runnable
  - `039`: `query:rowsort:nullif` `+15` pass / `+28` runnable
  - `040`: `query:rowsort:datetime:dates` `+8` pass / `+63` runnable
  - `041`: `query:rowsort:datetime:interval` `+4` pass / `+95` runnable
  - `042`: `query:rowsort:strings` `+3` pass / `+22` runnable
  - `043`: `query:rowsort:binary` `+1` pass / `+36` runnable
  - `044`: `query:rowsort:order` `+0` pass / `+152` runnable, recorded as the new zero-gain stop round
- Final global snapshot after Round `044`:
  - artifact: `.artifacts/coverage/snapshots/044/global-summary.json`
  - `8184` total cases
  - `2419` passing cases
  - `5765` failing cases
  - `85` fixtures
  - summary category counts:
    - `pass`: `3071`
    - `compatibility_gap`: `99`
    - `runtime_error`: `1662`
- Full post-loop verification completed:
  - `CARGO_BUILD_JOBS=20 cargo test --manifest-path rust/Cargo.toml`
  - `python3 -m unittest benchmarks.clickbench.tests.test_clickbench`
  - `ctest --test-dir _build/Release/_build/Release -R 'bolt_cli(_compat|_runtime)?_test' --output-on-failure`

## Uncommitted Changes In `bolt`
These local changes are present in `~/Workspace/bolt`:

```text
 M bolt/substrait/SubstraitToBoltPlan.cpp
 M bolt/substrait/tests/CMakeLists.txt
?? bolt/substrait/tests/ReadRelFilterConversionTest.cpp
```

These unrelated pre-existing local changes are also still present and were not touched as part of the latest `bolt-cli` progress:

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

## Important Notes
- Rebuilding `bolt-cli` after the local `bolt` filter patch did not change the full ClickBench baseline. The resulting ledger still reported the same `5` filter runtime gaps, which implies the rebuilt `bolt-cli` binary is not yet consuming a freshly rebuilt `bolt_engine` from the modified source tree.
- A direct `cmake --build /home/zhangxffff/Workspace/bolt/_build/Release --target bolt_engine -- -j2` attempt is blocked by unrelated compile failures in:
  - `bolt/common/base/SimdUtil.h` via `BitUtil.cpp`
- The current Stage `03` `frontend_gap` bucket remains heuristic. The Stage `02` contract does not emit it explicitly.
- Full ClickBench fidelity may still require helper-side table options such as `binary_as_string=true`.
- Hosted CI still cannot provision `bolt/main@local/dev` in a stable way, so all real-binary CI expansion remains downstream of that packaging/provisioning problem.

## Latest Coverage Campaign
- The `query:error` coverage-first campaign completed Rounds `045-068` using extracted upstream query-error blocks rather than whole-file imports.
- Positive fronts landed across timestamp, map, array, math, scalar, encoding, decimal, regexp, select, and Spark URL/date helpers.
- Round `068` (`query:error:aggregate`) was the new zero-gain stop:
  - `35` cases
  - `35` runnable
  - `0` pass
  - stable failure: `invalid_json_contract`
- The corrected global snapshot after Round `068` is:
  - artifact: `.artifacts/coverage/snapshots/068/global-summary.json`
  - `4471` total cases
  - `1353` passing cases
  - `3118` failing cases
  - summary category counts:
    - `pass`: `1575`
    - `compatibility_gap`: `50`
    - `runtime_error`: `963`
- The `statement:error` coverage-first campaign then completed Rounds `069-079` using extracted upstream statement-error blocks.
- Positive fronts landed across Spark `format_string`, datetime timestamps/dates, `expr`, `set_variable`, string literal, bitwise getters, and Spark `mod` / `pmod`.
- Round `079` (`statement:error:aggregate`) is the new zero-gain stop:
  - `38` cases
  - `38` runnable
  - `0` pass
  - stable failure: `invalid_json_contract`
- The corrected global snapshot after Round `079` is:
  - artifact: `.artifacts/coverage/snapshots/079/global-summary.json`
  - `4595` total cases
  - `1397` passing cases
  - `3198` failing cases
  - summary category counts:
    - `pass`: `1575`
    - `compatibility_gap`: `51`
    - `runtime_error`: `1006`
- The `query:basic` coverage-first campaign then resumed with extracted unsorted query blocks and completed Rounds `080-090`.
- Positive fronts landed across Spark `format_string`, array, expr, date_part, generic functions, string literal, timestamps, scalar, Spark `pmod`, and Spark `bit_count`.
- Round `090` (`query:basic:aggregate`) is the new zero-gain stop:
  - `701` cases
  - `701` runnable
  - `0` pass
  - stable failure mix: `invalid_json_contract (600)` plus `result_mismatch (101)`
- The corrected global snapshot after Round `090` is:
  - artifact: `.artifacts/coverage/snapshots/090/global-summary.json`
  - `8517` total cases
  - `2919` passing cases
  - `5598` failing cases
  - summary category counts:
    - `pass`: `3385`
    - `compatibility_gap`: `185`
    - `runtime_error`: `1665`

## Recommended Next Steps
1. Start the next coverage-first loop from a fresh extracted-file probe of the remaining unconsumed patterns; do not re-enter the aggregate fronts immediately.
2. Keep both aggregate invalid-JSON fronts in the TODO queue:
  - `query:error:aggregate.invalid_json_contract`
  - `statement:error:aggregate.invalid_json_contract`
  - `query:basic:aggregate.zero_gain`
3. Keep aggregate rewrite/lowering separate from the active fast-growth loop; it is still a planned follow-up, not the next low-cost coverage front.
4. Decide whether to solve the `bolt_engine` baseline build failure first, or park `INV-B` until the engine build is healthy again.

## Latest Loop Status
- The `query:error` campaign now has no remaining unfronted upstream cases.
- Rounds `245-257` exhausted the remaining singleton `query:error` files and added `+13` pass / `+13` runnable.
- The first `statement:ok` bootstrap wave then covered:
  - `min_max/list.slt`
  - `min_max/large_list.slt`
  - `string/string.slt`
- Rounds `258-260` were a zero-gain stop:
  - `34` runnable
  - `0` pass
  - stable failure family: `expectation_mismatch`
- The latest global snapshot is:
  - artifact: `.artifacts/coverage/snapshots/260/global-summary.json`
  - `28690` total cases
  - `12092` passing cases
  - `16598` failing cases
  - summary category counts:
    - `pass`: `12517`
    - `frontend_gap`: `9793`
    - `compatibility_gap`: `483`
    - `runtime_error`: `5300`
- Round `261` reopened labeled `query:rowsort` headers and fronted the remaining `group_by.slt` rowsort residual:
  - `328` runnable
  - `0` pass
  - stable failure family: `result_mismatch`
- Rounds `262-264` then switched to the `statement:error` residual queue and added `+49` pass / `+51` runnable:
  - `262` `statement:error:errors_residual` -> `20/21`
  - `263` `statement:error:select_residual` -> `17/17`
  - `264` `statement:error:prepare_residual` -> `12/13`
- Current loop implication:
  - `statement:ok` bootstrap is not the next fast-growth line
  - `query:rowsort:group_by_residual` is no longer a growth front
  - `statement:error` residual still has positive yield
  - `statement:count` remains attractive on paper, but representative `create/drop table` examples currently crash `bolt-cli` with `SIGSEGV`, so that line needs debugging before it becomes the next active campaign
