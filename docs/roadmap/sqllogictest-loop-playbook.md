# Sqllogictest Coverage Loop Playbook

## Purpose
This document is the single operational playbook for the coverage-first sqllogictest loop. It is intentionally procedural. Use it to run each round the same way, measure the same numbers, and decide quickly whether a testcase pattern should be promoted or deferred.

## Primary Goal
Maximize the number of upstream DataFusion sqllogictest testcases that can be:
- parsed
- executed
- classified
- and, when possible, passed

This loop optimizes for testcase coverage growth, not for perfect per-feature completeness.

## Loop Invariants
- One active pattern per round.
- At most one adjacent sub-pattern may ride along if it shares the same implementation path.
- Every round must produce both machine-readable metrics and human-readable history.
- If a round adds newly passing testcases, it must end with its own git commit.
- If a pattern repeatedly fails for one stable out-of-scope reason, move it to TODO immediately.
- Bulk sqllogictest execution must be file-parallel only, with a hard cap of `12` jobs.
- The campaign must run for at least `10` rounds before stopping for lack of growth.
- After round `10`, the loop may stop only when a completed round adds `0` new passing cases.
- Every `3` rounds, run one broader global coverage snapshot in addition to the active-pattern sweep.

## Active Pattern Queue
Current queue, highest value first:
1. `query:basic`
2. `query:rowsort`
3. `query:error`
4. richer `statement:error`
5. `statement:count`
6. `skipif` / `onlyif`

## Per-Round Workflow
### Phase 0: Choose
Inputs:
- current pattern inventory
- last coverage summary
- current TODO backlog

Output:
- `round_id`
- `active_pattern`
- optional `adjacent_subpattern`

### Phase 1: Mine
Goal:
- extract a deterministic manifest for the active pattern

Required output:
- `rust/bolt_sqllogictest/fixtures/upstream_manifests/<pattern-id>.json`

Manifest contents:
- `pattern_id`
- `total_cases`
- `sample_cases`
- `broad_cases`
- `representative_files`
- `setup_flags`
- `estimated_risk`

### Phase 2: Test First
Goal:
- create failing tests and curated fixtures before modifying runner code

Required output:
- curated sample fixtures for the active pattern
- failing parser/report tests that prove the pattern is unsupported today

### Phase 3: Implement
Goal:
- add the smallest parser/executor/report support needed for the active pattern

Constraints:
- do not widen support beyond the active pattern unless it is required to keep the implementation coherent
- preserve deterministic report ordering
- preserve `--jobs 1` serial debugging mode
- broad runs must never exceed `12` jobs

### Phase 4: Sample Measure
Goal:
- run only the pattern sample set first

Required checks:
- parser acceptance
- runnable count
- pass count
- stable top failure reasons

Decision:
- if failures are still parser-contract level, continue implementation
- if sample behavior is stable enough, continue to broad sweep

### Phase 5: Broad Measure
Goal:
- run only the broader corpus slice for the active pattern

Execution rule:
- shard by fixture file
- max jobs: `12`
- deterministic merge order

Required output:
- `.artifacts/coverage/<round-id>/summary.json`

### Phase 6: Decide
Pattern state must be exactly one of:
- `supported`
- `pending`
- `todo_optional_gap`

Decision rule:
- `supported` if the pattern meaningfully increases stable runnable/pass coverage
- `todo_optional_gap` if failures collapse to one stable unsupported reason
- `pending` only if the next step is obvious and narrowly scoped
- campaign rule:
  - rounds `001-010` continue regardless of local stagnation unless the repo becomes blocked
  - after round `010`, stop only when `new passes this round == 0`

### Phase 7: Record
Always update:
- `docs/roadmap/testcase-coverage-history.md`
- `docs/roadmap/testcase-pattern-todo.md` when applicable

History entry must include:
- round id
- target pattern
- sample/broad counts
- runnable/pass/fail deltas
- new TODO entries
- top failure reasons
- related commit
- whether this round also triggered a global snapshot

### Phase 8: Commit
If the round adds any newly passing testcase:
- create one dedicated commit immediately
- do not merge it with the next round

Commit subject format:
- `feat: coverage round <round-id> support <pattern-id> (+<new-pass> pass, +<new-runnable> runnable)`

Commit body:
- `Patterns:`
- `Sample:`
- `Broad:`
- `Delta:`
- `Top failures:`
- `Artifacts:`

### Phase 9: Global Snapshot Gate
After every third completed round (`003`, `006`, `009`, ...):
- run a broader cross-pattern coverage snapshot
- record the snapshot artifact path in the round history
- compare total runnable/passing counts against the previous snapshot
- use the delta to re-rank the next three-round batch

## Parallel Subagent Orchestration
### Subagent A: Corpus Miner
Write scope:
- `rust/bolt_sqllogictest/fixtures/upstream_manifests/*`

Responsibilities:
- build the pattern manifest
- choose representative sample cases
- choose the broad slice

Starts:
- immediately after pattern selection

### Subagent B: Runner Core
Write scope:
- `rust/bolt_sqllogictest/src/lib.rs`
- `rust/bolt_sqllogictest/src/main.rs`

Responsibilities:
- implement parser/executor/report support for the active pattern
- implement or maintain file-level parallel execution with max `12` jobs

Starts:
- after Subagent A returns the manifest

### Subagent C: Test And Fixture Worker
Write scope:
- `rust/bolt_sqllogictest/tests/*`
- `rust/bolt_sqllogictest/fixtures/curated/*`

Responsibilities:
- write failing tests first
- create curated upstream-derived fixtures for the active pattern
- keep report assertions stable

Starts:
- immediately after pattern selection

### Subagent D: Measurement Worker
Write scope:
- `.artifacts/coverage/*`
- optional helper scripts under `scripts/sqllogictest/*`

Responsibilities:
- run sample sweep
- run broad sweep
- generate machine-readable coverage summary

Starts:
- once sample fixtures and runner support are available

### Subagent E: History And TODO Worker
Write scope:
- `docs/roadmap/testcase-coverage-history.md`
- `docs/roadmap/testcase-pattern-todo.md`
- `docs/roadmap/current-context.md`

Responsibilities:
- append round summary
- append TODO entries for deferred patterns
- update current context snapshot

Starts:
- after Subagent D produces the summary

### Main Thread
Responsibilities:
- select the pattern
- ensure write scopes remain disjoint
- review and integrate subagent results
- enforce commit rule

## Round 001
- `round_id`: `001`
- `active_pattern`: `query:basic`
- `sample_target`: `10-25` cases
- `broad_target`: the first broad upstream-derived `query:basic` slice that does not require catalog or external setup beyond the current thin wrapper
- success condition:
  - first real upstream query pass/fail baseline exists
  - at least one new upstream testcase becomes runnable
  - if any new testcase passes, commit the round immediately
