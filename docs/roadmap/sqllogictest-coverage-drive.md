# Sqllogictest Coverage Drive

## Summary
This document defines the coverage-first execution strategy for Stage `04`. The goal is no longer to grow the runner by tiny feature slices in isolation. The goal is to maximize the number of upstream DataFusion sqllogictest testcases that can be parsed, executed, and classified as quickly as possible.

The unit of work is a testcase pattern, not a single feature. Each pattern is ranked by coverage value and implemented only until it becomes either:
- `supported`
- `todo_optional_gap`

There is no long-lived "half-supported" state.

## Current Baseline
Upstream scan source:
- `/home/zhangxffff/Workspace/datafusion/datafusion/sqllogictest/test_files`

Current coarse testcase-pattern counts:

| Pattern | Cases | Files |
| --- | ---: | ---: |
| `query:basic` | 10142 | 249 |
| `query:rowsort` | 1088 | 64 |
| `statement:ok` | 3471 | 165 |
| `statement:error` | 399 | 58 |
| `statement:count` | 94 | 18 |

Current runner state:
- stable local support for a thin `statement` subset
- no upstream `query` support yet
- real upstream coverage still tiny relative to corpus size

## Pattern Model
A testcase pattern is the smallest reusable compatibility unit that predicts coverage gain. Each pattern should be described by:
- directive family
- expectation form
- result ordering mode
- setup requirements
- likely engine-risk class

Examples:
- `statement:ok`
- `statement:error`
- `statement:count`
- `query:basic`
- `query:rowsort`

## Ranking Rule
Every pattern should be ranked before implementation with these weighted criteria:

`score = 5*corpus_weight + 3*implementation_reuse + 2*oracle_determinism + 2*clickbench_overlap - 4*unsupported_risk - 5*setup_scope`

Suggested scoring notes:
- `corpus_weight`: unlocked testcase count
- `implementation_reuse`: how much current runner/reporting can be reused
- `oracle_determinism`: exact compare and stable categories rank highest
- `clickbench_overlap`: whether the pattern also advances ClickBench repair fronts
- `unsupported_risk`: how likely the failures are dominated by known engine gaps
- `setup_scope`: penalty for catalog, external files, session setup, or multi-statement assumptions

## Recommended Execution Order
1. `query:basic`
2. `query:rowsort`
3. shared error-text matching for richer `query error` and `statement:error`
4. `statement:count`
5. `skipif` / `onlyif` import unlockers
6. lower-value or setup-heavy patterns

## Coverage Loop
Each round follows the same sequence:

1. Scan
- refresh the pattern inventory
- update counts and representative files

2. Rank
- choose the next one or two patterns only

3. Implement
- add the minimum parser/executor/report support for that pattern

4. Measure
- run the fast sample sweep
- if the sample looks healthy, run the broader pattern-only sweep

5. Decide
- `supported` if the pattern is stable enough to keep
- `todo_optional_gap` if failures collapse to stable unsupported reasons

6. Record
- append round metrics to [Testcase Coverage History](./testcase-coverage-history.md)
- append deferred patterns to [Testcase Pattern TODO](./testcase-pattern-todo.md)

7. Commit
- if the round produces any newly passing testcase, create a git commit immediately
- do not batch multiple successful rounds into one commit
- if a round produces only docs/TODO updates and zero new passing testcases, a commit is optional

Campaign-level rule:
- run at least `10` rounds before considering a stop condition
- after round `010`, stop only when a completed round adds `0` new passing cases
- after every `3` rounds, run one broader global snapshot to measure total coverage growth outside the active pattern

## Fast Coverage Measurement
To keep the loop short, coverage measurement should happen in three layers:

### Layer 1: Parser Acceptance
Goal:
- prove that the active pattern sample parses into the runner's internal model

Cost:
- seconds

### Layer 2: Pattern Smoke
Goal:
- run `10-25` representative cases for the active pattern against the local `bolt-cli`
- confirm parser, execution, and report paths work end to end

Cost:
- minutes

### Layer 3: Pattern Full Sweep
Goal:
- run the active pattern across the broader upstream subset
- do not run unrelated patterns in this step

Cost:
- usually minutes to tens of minutes

### Layer 4: Global Snapshot
Goal:
- occasional whole-corpus rollup for management visibility
- required after rounds `003`, `006`, `009`, and every third round thereafter

Cost:
- highest

## Parallel Execution Rule
Sqllogictest broad sweeps should run in parallel whenever the current fixture set allows file isolation.

Execution model:
- shard by fixture file, not by individual testcase
- preserve deterministic fixture ordering in merged output
- default jobs: `min(12, fixture_count, available_cpu)`
- hard cap: `12`
- always allow `--jobs 1` for serial debugging

This gives the best trade-off between speed and determinism.

## Required Per-Round Artifacts
Every round must produce:

### Machine Output
- `.artifacts/coverage/<round-id>/summary.json`

Required fields:
- `round_id`
- `target_patterns`
- `sample_cases`
- `broad_cases`
- `runnable_cases`
- `passed_cases`
- `failed_cases`
- `classified_failures`
- `skipped_cases`
- `new_supported_patterns`
- `new_todo_patterns`
- `top_failure_reasons`
- `artifacts`

### Human Output
- append one section to [Testcase Coverage History](./testcase-coverage-history.md)
- every third round also note the global snapshot artifact and delta against the previous snapshot

### Version Control Output
- when `passed_cases` increases or a previously failing testcase becomes passing, create one commit for that round
- include the round details directly in the commit message

Recommended commit format:

Subject:
- `feat: coverage round <round-id> support <pattern-id> (+<new-pass> pass, +<new-runnable> runnable)`

Body:
- `Patterns:` active pattern ids
- `Sample:` sample case counts and pass rate
- `Broad:` broad case counts and pass rate
- `Delta:` new runnable, new pass, new TODO pattern counts
- `Top failures:` dominant remaining reasons
- `Artifacts:` summary JSON path and history section reference

## Subagent Decomposition
### Subagent A: Corpus Miner
Write scope:
- `rust/bolt_sqllogictest/fixtures/upstream_manifests/*`
- coverage inventory docs if added later

Responsibilities:
- scan upstream corpus
- emit pattern manifests and representative samples
- keep counts current

### Subagent B: Runner Core
Write scope:
- `rust/bolt_sqllogictest/src/lib.rs`
- `rust/bolt_sqllogictest/src/main.rs`

Responsibilities:
- add parser/executor support for the active pattern
- own `--jobs` file-level parallel execution, capped at `12`

### Subagent C: Test And Fixture Worker
Write scope:
- `rust/bolt_sqllogictest/tests/*`
- `rust/bolt_sqllogictest/fixtures/curated/*`
- imported upstream pattern samples

Responsibilities:
- lock parser and report behavior
- maintain curated samples for the active pattern

### Subagent D: Measurement Worker
Write scope:
- `.artifacts/coverage/*`
- helper scripts under `scripts/sqllogictest/*` if added

Responsibilities:
- run smoke/full pattern sweeps
- produce machine-readable coverage summaries

### Subagent E: History And TODO Worker
Write scope:
- `docs/roadmap/testcase-coverage-history.md`
- `docs/roadmap/testcase-pattern-todo.md`
- `docs/roadmap/current-context.md`

Responsibilities:
- append round summaries
- record deferred unsupported patterns
- keep the high-level baseline current

### Main Thread
Responsibilities:
- choose the active pattern
- resolve conflicts between workers
- integrate and verify returned slices
- enforce the commit rule when a round adds new passing testcases

## Initial Task Queue
### Round 1
- active pattern: `query:basic`
- sample size: `10-25`
- objective: first upstream query pass/fail baseline

### Round 2
- active pattern: `re-rank after Round 001`
- sample size: `10-25`
- objective: choose the highest pass-yield pattern rather than following a fixed queue blindly

### Round 3
- active pattern: highest remaining pass-yield pattern
- objective: finish the first three-round batch and record the first global snapshot

### Round 4
- active pattern: re-rank from the first global snapshot
- objective: continue the next three-round batch with the highest expected gain
