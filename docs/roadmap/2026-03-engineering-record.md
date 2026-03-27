# 2026-03 Engineering Record

This document is a detailed engineering record for the recent `bolt` and
`bolt-cli` work. It is intended to let a future reader understand:

- what problem we were solving
- why the repo split and compatibility layer exist
- what architecture was chosen
- what was implemented in each stage
- how ClickBench and DataFusion sqllogictest were used to drive the work
- what stable versions exist today
- how to use the current system
- what still fails and how failures are grouped

This document complements, but does not replace, the staged roadmap documents in
`docs/roadmap/` and the shorter checkpoint doc in
[`final-stability-checkpoint-2026-03-26.md`](/home/zhangxffff/Workspace/bolt-cli/docs/roadmap/final-stability-checkpoint-2026-03-26.md).
For the fullest long-form archive, also see
[`2026-03-complete-history-and-status.md`](/home/zhangxffff/Workspace/bolt-cli/docs/roadmap/2026-03-complete-history-and-status.md).

---

## 1. Background

The original problem was not just "run SQL against Bolt". The real problem was
to build a standalone developer-facing entry point that could:

1. accept SQL directly
2. plan through DataFusion
3. lower DataFusion-produced Substrait into a Bolt-compatible form
4. execute through Bolt
5. report failures in a machine-readable way
6. scale from a minimal MVP to broad compatibility campaigns

The work started inside the `bolt` repository, but that quickly created two
conflicting concerns:

- `bolt` should remain the canonical execution engine and Conan provider
- the SQL planner, CLI surface, and DataFusion-specific compatibility layer were
  really a separate product surface

That drove the split into:

- `bolt`: execution engine, canonical Substrait consumer, Conan package
- `bolt-cli`: standalone CLI, planner helper, DataFusion-specific rewrite layer,
  benchmarking, compatibility harnesses, CI loops, and operator-facing docs

This repo split is the most important architectural decision in the whole effort.

---

## 2. Top-Level Design

### 2.1 Architecture

The working architecture is:

1. user SQL enters `bolt-cli`
2. `bolt-cli` marshals a request to the Rust helper
3. the Rust helper uses DataFusion to produce Substrait
4. `bolt-cli` rewrites that Substrait into a Bolt-compatible subset
5. `bolt-cli` validates the rewritten plan
6. `bolt` converts canonical Substrait to a Bolt plan and executes it
7. `bolt-cli` emits structured JSON output or structured failure categories

In short:

`SQL -> DataFusion -> Substrait -> bolt-cli rewrite -> Bolt-compatible Substrait -> bolt -> results`

### 2.2 Boundary Decision

One key design choice was to keep the DataFusion-specific normalization layer in
`bolt-cli`, not in `bolt`.

Reasoning:

- `bolt` should support its canonical Substrait contract
- `bolt-cli` is the right place for DataFusion-specific lowering, aliasing,
  remapping, and compatibility shims
- if a rewritten plan is still unsupported by canonical `bolt`, that should be
  treated as a Bolt-side residual gap, not silently hidden by widening the
  contract in the engine

This design was later written into
[`substrait-compatibility-layer.md`](/home/zhangxffff/Workspace/bolt-cli/docs/roadmap/substrait-compatibility-layer.md).

### 2.3 Why Two Validation Surfaces

We used two different compatibility surfaces because they answer different
questions:

- ClickBench answers: "Can realistic analytical queries execute end to end?"
- DataFusion sqllogictest answers: "How broad is the SQL and planner compatibility surface?"

ClickBench is coarse but real. sqllogictest is broad but synthetic.

Both were necessary.

---

## 3. Technology Choices

### 3.1 Bolt

- Language: C++17
- Build: Conan + CMake + Ninja, top-level Makefile
- Role: execution engine, canonical Substrait consumer, runtime

### 3.2 Bolt CLI

- C++ for the CLI runtime, compatibility validator, and Substrait rewrite layer
- Rust for the DataFusion planning helper and sqllogictest runner
- Python for ClickBench harnessing and machine-readable ledger generation

### 3.3 Why This Mix

This split was intentional:

- Rust is the natural home for DataFusion integration
- C++ is the natural home for Bolt runtime integration and low-latency plan
  rewrite/validation before handing off to the engine
- Python is the fastest way to build repeatable benchmark orchestration and JSON
  ledgers

This is not accidental polyglot complexity. Each language is used where it
reduces friction.

---

## 4. Stage-by-Stage History

### Stage 00: Overview and Roadmap Framing

Goal:

- define the staged roadmap
- clarify repo boundaries
- avoid trying to land everything at once

Outcome:

- staged roadmap documents were created
- repo split direction became explicit

### Stage 01: Foundation Build and Protocol

Goal:

- bootstrap a standalone `bolt-cli`
- establish Conan/CMake/Cargo wiring
- define request/response foundations

Outcome:

- standalone foundation landed
- editable `bolt` consumption worked
- early helper/CLI plumbing existed

### Stage 02: MVP Query Path

Goal:

- close a minimal Parquet-only SQL path
- support `SELECT 1`
- support explicit `--table name=path`
- support DataFusion planning and Bolt execution

Outcome:

- Stage 02 was explicitly closed as a Parquet-only MVP
- output contracts for `compatibility_gap`, `runtime_error`, and
  `protocol_error` were stabilized

### Stage 03: ClickBench and Compatibility

Goal:

- measure realistic analytical compatibility
- convert failures into a stable machine-readable ledger
- use the ledger to drive actual engine and rewrite work

Major results:

- a ClickBench harness was built in Python
- both seed and full corpus modes were supported
- the ledger contract was frozen
- `repair_priority` was added
- timeout classification was added later as a first-class bucket

ClickBench progression, at a high level:

- early state: `0/43` pass
- mid state: aggregate and filter families dominated
- current stable checkpoint: `27/43` pass

### Stage 04: sqllogictest and CI

Goal:

- move beyond one or two smoke cases
- build a broad compatibility campaign loop
- store every round's results
- establish repo-local CI first, then broader coverage

Major results:

- `bolt_sqllogictest` runner was implemented
- smoke and curated fixtures were added
- known-failure metadata and report schema were added
- repo-local PR smoke CI landed
- execution changed from feature-first to coverage-first
- hundreds of loop rounds were run and recorded

Important design shift:

The early loop strategy was too narrow and repeatedly optimized small isolated
features. That was replaced by a coverage-first loop:

- scan corpus
- pick high-yield pattern
- implement minimal support
- measure coverage delta
- record new pass counts
- stop on zero-gain fronts

That change produced most of the sqllogictest growth.

---

## 5. Important Design Decisions and Why They Were Made

### 5.1 Repo Split

Reason:

- the planner and compatibility shim evolved faster than the engine
- mixing them directly into `bolt` made ownership and review unclear

Result:

- long-term cleaner product boundary
- `bolt` stays engine-first
- `bolt-cli` owns compatibility-first user surfaces

### 5.2 Rewrite Layer Lives in `bolt-cli`

Reason:

- DataFusion does not emit exactly the same shapes that Bolt likes to consume
- those normalizations are frontend compatibility work, not engine semantics

Result:

- `bolt` remains canonical
- `bolt-cli` owns lowering from "DataFusion Substrait" to "Bolt-compatible
  Substrait"

### 5.3 Coverage-First sqllogictest

Reason:

- feature-by-feature hand tuning did not grow real testcase coverage quickly
- the corpus needed to be attacked by high-yield pattern, not by narrow polish

Result:

- a loop model with round history, snapshots, and TODO transfer
- per-round commits when pass count increased
- explicit zero-gain stop rules

### 5.4 ClickBench as Ledger-Driven Engineering

Reason:

- "it crashes" or "it fails" is not enough
- without a stable ledger, baselines were hard to compare and fix prioritization
  was noisy

Result:

- a stable ClickBench ledger
- explicit buckets
- later, explicit `timeout` classification

---

## 6. Implementation Results

### 6.1 In `bolt-cli`

Major delivered components:

- standalone CLI runtime
- Rust DataFusion helper
- Substrait compatibility validator
- Substrait rewrite layer
- ClickBench harness
- sqllogictest runner
- PR smoke CI
- roadmap and checkpoint documentation

Notable later improvements:

- aggregate metadata rewrite after projected-read remap
- typed aggregate extension handling like `count:str`
- explicit timeout handling in ClickBench

### 6.2 In `bolt`

Major delivered or integration-validated fixes:

- editable Conan support for external consumer correctness
- Substrait support export for external CLI consumer
- mixed-width arithmetic coercion
- mixed-width comparator coercion
- read projection field mapping fixes
- casted residual read filter handling
- field-reference bounds fixes
- `LIKE` residual handling
- cast on identity-mapped lazy inputs

These were not random patches. They came from repeated ClickBench and targeted
Substrait repro reduction.

---

## 7. Stable Versions and Current Working Branches

### Stable Checkpoints

`bolt`

- stable worktree:
  `/home/zhangxffff/.config/superpowers/worktrees/bolt/clickbench-integration`
- stable source checkpoint: `7c355c1`

`bolt-cli`

- stable source checkpoint: `a11dd52`
- stable binary worktree:
  `/home/zhangxffff/.config/superpowers/worktrees/bolt-cli/stable-binary`
- stable binary checkpoint: `b5ea5fa`

### Main Working Trees Now

To avoid mixing stable usage with old dirty development state, the main
workspace trees were switched onto local stable branches:

`bolt`

- branch: `stable/20260326-clickbench`
- head: `7c355c1`

`bolt-cli`

- branch: `stable/20260326-checkpoint`
- head: `f10cffc`

The previous dirty states were preserved in stash entries:

- `bolt`: `stash@{0}` `auto-stash-before-switch-to-stable-20260326-bolt`
- `bolt-cli`: `stash@{0}` `auto-stash-before-switch-to-stable-20260326-bolt-cli`

---

## 8. Current Effect

### 8.1 ClickBench

Fresh stable result:

- `43` total
- `27` pass
- `13` runtime_gap
- `3` converter_gap
- `0` timeout

This is a meaningful improvement over the earlier stable public baseline:

- old: `23 pass / 14 runtime_gap / 3 converter_gap / 3 timeout`
- new: `27 pass / 13 runtime_gap / 3 converter_gap / 0 timeout`

Queries that notably moved:

- `q0` timeout -> pass
- `q21` runtime_gap -> pass
- `q23` timeout / like-family residual -> pass
- `q29` timeout -> pass

### 8.2 DataFusion sqllogictest

Fresh curated regression status:

- `29905` total
- `12643` matched / passed
- `17262` failed
- `2` known-failure cases

This is not a unique-upstream denominator. It is the current expanded curated
regression corpus after many coverage loops.

### 8.3 Practical Meaning

Today the system is no longer a toy or a narrow MVP:

- it has a stable CLI
- it has a repeatable benchmark harness
- it has a large SQL compatibility regression corpus
- it has a documented stability checkpoint
- it has a clear remaining failure taxonomy

It is not finished, but it is now tractable.

---

## 9. Current Failure Taxonomy

### 9.1 ClickBench

#### Family A: `missing_column_id`

- queries: `q2,q3,q9,q18,q27,q28,q32`
- count: `7`
- symptom:
  `Reason: Missing the column with id '<n>'`
- likely area:
  `bolt/substrait/SubstraitToBoltExpr.cpp`

This is currently the largest ClickBench failure family.

#### Family B: `parse_type_unsupported`

- queries: `q22,q40,q42`
- count: `3`
- symptom:
  `Parsing for Substrait type not supported`
- likely area:
  `bolt/substrait/SubstraitParser.cpp`

#### Family C: `unsupported type conversion from INTEGER to DATE`

- queries: `q38,q39,q41`
- count: `3`
- likely area:
  cast/type conversion around projected or grouped expressions

#### Family D: converter crash `-11`

- queries: `q6,q36,q37`
- count: `3`
- current state:
  still unresolved after the identity-mapped lazy cast fix

### 9.2 sqllogictest

Top failure combinations:

- `result_mismatch + frontend_gap`: `8435`
- `result_mismatch + runtime_error`: `4973`
- `result_mismatch + pass`: `2424`
- `invalid_json_contract + <none>`: `629`
- `expectation_mismatch + frontend_gap`: `566`
- `result_mismatch + compatibility_gap`: `229`

Interpretation:

- the largest remaining body is still frontend/planner compatibility
- runtime coverage is broad enough that runtime mismatches are now a second
  major bucket
- `invalid_json_contract` is still a standalone residual class and should remain
  explicitly tracked

---

## 10. Usage Guide

### 10.1 Stable `bolt-cli` Binary

Use:

```bash
/home/zhangxffff/.config/superpowers/worktrees/bolt-cli/stable-binary/_build/Release/_build/Release/cpp/bolt-cli
```

Smoke:

```bash
bolt-cli --format json 'SELECT 1'
bolt-cli --format json --dump_substrait 'SELECT 1'
```

### 10.2 Running ClickBench

Example:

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

### 10.3 Running sqllogictest

Example:

```bash
cd /home/zhangxffff/.config/superpowers/worktrees/bolt-cli/sqllogictest-loop-sidecar
cargo run --manifest-path rust/Cargo.toml -p bolt_sqllogictest --bin bolt_sqllogictest -- \
  --bolt-cli /home/zhangxffff/.config/superpowers/worktrees/bolt-cli/stable-binary/_build/Release/_build/Release/cpp/bolt-cli \
  --fixture rust/bolt_sqllogictest/fixtures/curated \
  --jobs 12
```

### 10.4 Reusing the Stable Source Trees

Current main worktrees are already switched to stable branches:

- `bolt`: `stable/20260326-clickbench`
- `bolt-cli`: `stable/20260326-checkpoint`

If old in-progress edits are needed again, apply the stash entries selectively
instead of blindly popping them.

---

## 11. What Was Learned

1. A compatibility layer must live at the product boundary, not in the engine.
2. Benchmarks need ledgers, not anecdotes.
3. sqllogictest progress comes from pattern coverage, not local perfectionism.
4. Stable binaries need isolated worktrees and clean integration baselines.
5. Fresh full reruns are the only trustworthy way to compare progress after
   large patch stacks.
6. The biggest engineering accelerant was not one patch; it was reducing the
   work to a small number of named failure families.

---

## 12. Remaining Work

### Highest Priority

ClickBench:

1. `missing_column_id`
2. `parse_type_unsupported`
3. `INTEGER -> DATE` conversion family
4. converter `-11` family

### Secondary Priority

sqllogictest:

1. repair the global snapshot gate
2. continue the sidecar loop on the stable binary
3. attack `frontend_gap` and `runtime_error` mismatch-heavy fixture families

### Deferred / Optional

- broader canonical Bolt support that remains unsupported even after rewrite
- later roadmap stages `05`, `06`, and optional `07`

---

## 13. Related Documents

- [00-overview.md](/home/zhangxffff/Workspace/bolt-cli/docs/roadmap/00-overview.md)
- [01-foundation-build-and-protocol.md](/home/zhangxffff/Workspace/bolt-cli/docs/roadmap/01-foundation-build-and-protocol.md)
- [02-mvp-query-path.md](/home/zhangxffff/Workspace/bolt-cli/docs/roadmap/02-mvp-query-path.md)
- [03-clickbench-and-compatibility.md](/home/zhangxffff/Workspace/bolt-cli/docs/roadmap/03-clickbench-and-compatibility.md)
- [04-sqllogictest-and-ci.md](/home/zhangxffff/Workspace/bolt-cli/docs/roadmap/04-sqllogictest-and-ci.md)
- [substrait-compatibility-layer.md](/home/zhangxffff/Workspace/bolt-cli/docs/roadmap/substrait-compatibility-layer.md)
- [sqllogictest-coverage-drive.md](/home/zhangxffff/Workspace/bolt-cli/docs/roadmap/sqllogictest-coverage-drive.md)
- [sqllogictest-loop-playbook.md](/home/zhangxffff/Workspace/bolt-cli/docs/roadmap/sqllogictest-loop-playbook.md)
- [testcase-coverage-history.md](/home/zhangxffff/Workspace/bolt-cli/docs/roadmap/testcase-coverage-history.md)
- [testcase-pattern-todo.md](/home/zhangxffff/Workspace/bolt-cli/docs/roadmap/testcase-pattern-todo.md)
- [final-stability-checkpoint-2026-03-26.md](/home/zhangxffff/Workspace/bolt-cli/docs/roadmap/final-stability-checkpoint-2026-03-26.md)
