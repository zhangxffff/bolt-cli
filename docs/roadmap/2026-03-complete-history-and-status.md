# Complete History and Status Archive (March 2026)

This document is the long-form archive for the recent `bolt` + `bolt-cli`
effort. It is written for a reader who did not participate in the work and
needs enough context to understand:

- why this work exists
- why `bolt-cli` was split out of `bolt`
- what architecture was chosen
- what was implemented in each phase
- how ClickBench and DataFusion sqllogictest were used to drive engineering
- what stable branches, worktrees, and binaries exist now
- what currently works
- what still fails
- how to reproduce the current baselines

It is intentionally broader than the shorter checkpoint docs. Use this as the
entry document for the March 2026 effort.

Related summary documents:

- [2026-03-engineering-record.md](/home/zhangxffff/Workspace/bolt-cli/docs/roadmap/2026-03-engineering-record.md)
- [final-stability-checkpoint-2026-03-26.md](/home/zhangxffff/Workspace/bolt-cli/docs/roadmap/final-stability-checkpoint-2026-03-26.md)
- [current-context.md](/home/zhangxffff/Workspace/bolt-cli/docs/roadmap/current-context.md)

---

## 1. Background

The original need was not simply "run SQL on Bolt." The real problem was to
create a lightweight, repeatable developer surface that could:

1. accept SQL directly
2. plan through DataFusion
3. lower DataFusion-generated Substrait into a Bolt-compatible form
4. execute through Bolt
5. return stable, machine-readable output
6. scale from smoke tests to broad compatibility campaigns

This need existed because the pre-existing ways to validate Bolt behavior were
not good enough for fast iteration:

- Spark provided fidelity, but startup and plugin overhead were too heavy for
  inner-loop debugging.
- Standalone SQL engines such as DuckDB were convenient, but they did not
  validate Bolt semantics or runtime behavior.
- Direct engine-side Bolt tests were precise, but they lacked a developer-facing
  SQL entrypoint and did not naturally support corpus-style compatibility loops.

This drove the creation of `bolt-cli`.

### Why the Repo Split Happened

The work began inside the `bolt` repository. That became awkward quickly:

- `bolt` should remain the engine, canonical Substrait consumer, and Conan
  provider.
- The SQL CLI, DataFusion helper, rewrite layer, harnessing, CI loops, and
  operator docs behaved more like a separate product surface.

The long-term split therefore became:

- `bolt`: execution engine and canonical Substrait contract
- `bolt-cli`: standalone SQL surface, DataFusion helper, rewrite/lowering,
  compatibility harnesses, and operator-facing docs

That boundary is the single most important design decision of the whole effort.

---

## 2. High-Level Architecture

The working architecture is:

`SQL -> DataFusion -> Substrait -> bolt-cli rewrite -> validator -> bolt -> results`

Expanded:

1. A user invokes `bolt-cli` with one SQL statement.
2. `bolt-cli` sends the SQL to a Rust helper.
3. The Rust helper uses DataFusion to plan and emit Substrait.
4. `bolt-cli` rewrites that Substrait into a Bolt-compatible subset.
5. `bolt-cli` validates the rewritten plan and classifies obvious compatibility
   problems early.
6. The canonical rewritten Substrait is executed by `bolt`.
7. `bolt-cli` emits deterministic `json` or `table` output, including structured
   failures.

### Boundary Rules

The architectural rule that emerged is:

- `bolt-cli` owns `DataFusion Substrait -> Bolt-compatible Substrait`
- `bolt` owns `Bolt-compatible Substrait -> Bolt plan -> execution`

This means:

- DataFusion-specific aliasing, lowering, output remapping, and compatibility
  shims belong in `bolt-cli`.
- Canonical engine semantics belong in `bolt`.
- If a rewritten plan still fails in canonical `bolt`, that is a real engine or
  converter residual, not something to silently paper over in the CLI.

This design was later codified in
[substrait-compatibility-layer.md](/home/zhangxffff/Workspace/bolt-cli/docs/roadmap/substrait-compatibility-layer.md).

---

## 3. Technology Choices

### `bolt`

- Language: C++17
- Build: Conan + CMake + Ninja, wrapped by the repository Makefile
- Role: execution engine, canonical Substrait consumer, runtime

### `bolt-cli`

- C++:
  - CLI entrypoint
  - helper client
  - compatibility validator
  - Substrait rewrite layer
  - Bolt-backed runtime glue
- Rust:
  - DataFusion planning helper
  - sqllogictest runner
- Python:
  - ClickBench harness
  - ledger generation and failure bucketing

### Why This Polyglot Split Was Deliberate

- Rust was the natural fit for DataFusion integration.
- C++ was the natural fit for low-overhead runtime glue and plan rewriting
  immediately before handing off to Bolt.
- Python was the fastest way to orchestrate benchmark loops and emit stable JSON
  ledgers.

This was intentional division of labor, not accidental complexity.

---

## 4. Design Evolution

### 4.1 Early MVP Design

The first practical target was narrow and explicit:

- one-shot SQL execution
- explicit `--table name=path` bindings
- Parquet-first behavior
- deterministic JSON output
- stable contracts for:
  - `compatibility_gap`
  - `runtime_error`
  - `protocol_error`

This became the Stage 02 MVP.

### 4.2 Rewrite Layer Design

The initial question was whether Substrait normalization should live in `bolt`
or `bolt-cli`. The eventual answer was:

- DataFusion-specific normalization belongs in `bolt-cli`
- canonical engine support belongs in `bolt`

That decision kept engine semantics cleaner and made the CLI a proper
compatibility shim rather than a thin wrapper.

### 4.3 sqllogictest Strategy Shift

The early sqllogictest work was too feature-first. It led to repeated narrow
loops with poor growth in actually runnable cases.

The strategy changed to coverage-first:

1. scan corpus
2. pick a high-yield pattern
3. add the minimum support needed
4. run pattern-level sweeps
5. record `+pass / +runnable`
6. stop on zero-gain fronts and move on

That shift produced most of the later sqllogictest coverage growth.

### 4.4 ClickBench Strategy Shift

ClickBench also evolved. The early workflow mostly said "it fails." That was
not actionable enough. The solution was to make ClickBench ledger-driven:

- stable per-query JSON rows
- stable top-level summary
- explicit bucket counts
- explicit repair priority
- later, explicit timeout classification

That made full-corpus reruns directly usable for planning and triage.

---

## 5. Stage-by-Stage Progress

### Stage 00: Roadmap Framing

Goal:

- define the staged roadmap
- separate long-term architecture from immediate implementation

Result:

- staged roadmap landed
- repo split direction became explicit

### Stage 01: Foundation Build and Protocol

Goal:

- bootstrap a standalone `bolt-cli`
- establish Conan/CMake/Cargo wiring
- define the basic request/response shape

Result:

- editable `bolt` consumption worked
- helper and CLI foundations existed

### Stage 02: MVP Query Path

Goal:

- complete a minimal Parquet-only query path
- support `SELECT 1`
- support explicit `--table`
- support DataFusion planning plus Bolt execution

Result:

- Stage 02 was explicitly closed
- the first stable output and error contracts were frozen

### Stage 03: ClickBench and Compatibility

Goal:

- run realistic analytical queries end to end
- measure compatibility in a repeatable way
- convert failure reports into repair queues

Major results:

- Python ClickBench harness
- seed and full corpus modes
- stable ledger contract
- explicit `repair_priority`
- later, explicit `timeout` bucket

Progression:

- early baseline: `0/43` pass
- later stable checkpoint: `27/43` pass with `60s` timeout budget

### Stage 04: sqllogictest and CI

Goal:

- expand from smoke tests to broad SQL compatibility coverage
- preserve every round's progress
- build repo-local CI gates first

Major results:

- `bolt_sqllogictest` runner
- smoke and curated fixture layers
- known-failure metadata
- machine-readable report schema
- repo-local PR smoke CI
- coverage-first loop system with round history and snapshots

### Stages 05-07

These remained downstream of the Stage 03/04 core work. They were not the main
focus of the March 2026 effort.

---

## 6. What Was Actually Implemented

### In `bolt-cli`

Major components now present:

- standalone `bolt-cli` binary
- Rust/DataFusion frontend helper
- Substrait compatibility validator
- Substrait rewrite and lowering layer
- ClickBench harness
- sqllogictest runner
- PR smoke CI workflow
- roadmap, checkpoint, and history documents

Important later fixes:

- aggregate metadata rewrite after projected-read remap
- typed aggregate handling like `count:str`
- explicit ClickBench timeout classification via `--timeout-seconds`

### In `bolt`

Major engine-side or integration-validated fixes:

- editable Conan support for external consumer correctness
- Substrait support export for external CLI consumption
- mixed-width arithmetic coercion
- mixed-width comparator coercion
- read projection field mapping
- residual read-filter fallback
- field-reference bounds checks
- `LIKE` residual handling
- cast on identity-mapped lazy inputs
- stable-branch compatibility fixes needed to rebuild current stable branches

These were not arbitrary patches. They came from repeated ClickBench-led
repro reduction and focused Substrait or runtime tests.

---

## 7. Branches, Worktrees, and Stable References

### Current Stable Source Branches

`bolt`

- main workspace branch: `stable/20260326-clickbench`
- current head: `8e01eac`
- purpose: stable branch carrying the current ClickBench integration fixes plus
  fresh build-compatibility patches

`bolt-cli`

- main workspace branch: `stable/20260326-checkpoint`
- current head: `8f8d094`
- purpose: stable branch carrying the final March checkpoint docs and overview

### Historical Stable Checkpoint References

These older checkpoints still matter because they are the currently recommended
runtime references:

`bolt`

- integration worktree:
  `/home/zhangxffff/.config/superpowers/worktrees/bolt/clickbench-integration`
- checkpoint: `7c355c1`

`bolt-cli`

- stable binary worktree:
  `/home/zhangxffff/.config/superpowers/worktrees/bolt-cli/stable-binary`
- stable binary checkpoint: `b5ea5fa`

### Important Distinction: Stable Source vs Stable Binary

At the end of the March 2026 work, the currently recommended binary is still
the existing stable-binary worktree build, not the fresh rebuild from the main
stable source trees.

Reason:

- the stable source trees now rebuild farther than before
- `bolt_engine` can be rebuilt after compatibility patches
- but a fresh rebuilt `bolt-cli` from the stable source trees still aborts on
  `SELECT 1` in the `ConstantExpr -> BaseVector::wrapInConstant` runtime path

Therefore:

- recommended stable source references exist
- recommended stable runtime binary still points to the dedicated stable-binary
  worktree

### Recommended Runtime Binary

The practical stable binary to use today is:

`/home/zhangxffff/.config/superpowers/worktrees/bolt-cli/stable-binary/_build/Release/_build/Release/cpp/bolt-cli`

There is also a local convenience symlink created outside version control:

`/home/zhangxffff/Workspace/bolt-cli/_stable/20260326/bolt-cli`

The symlink is intentionally not committed because it contains a local absolute
path.

---

## 8. Current Functional State

### 8.1 Stable Binary Smoke

Validated commands:

```bash
/home/zhangxffff/.config/superpowers/worktrees/bolt-cli/stable-binary/_build/Release/_build/Release/cpp/bolt-cli --format json 'SELECT 1'
/home/zhangxffff/.config/superpowers/worktrees/bolt-cli/stable-binary/_build/Release/_build/Release/cpp/bolt-cli --format json --dump_substrait 'SELECT 1'
```

Both return `status:"ok"`.

### 8.2 ClickBench Compatibility Status

The latest internal ClickBench compatibility checkpoint documented in the
roadmap is:

- `43` total
- `27` pass
- `13` runtime_gap
- `3` converter_gap
- `0` timeout at `60s`

This was an improvement over the prior stable user-facing baseline:

- old: `23 pass / 14 runtime_gap / 3 converter_gap / 3 timeout`
- new: `27 pass / 13 runtime_gap / 3 converter_gap / 0 timeout`

Queries that notably improved in that progression:

- `q0`: timeout -> pass
- `q21`: runtime_gap -> pass
- `q23`: timeout/like-family residual -> pass
- `q29`: timeout -> pass

### 8.3 sqllogictest Compatibility Status

The latest stable curated regression checkpoint documented in the roadmap is:

- `29905` total
- `12643` matched / passed
- `17262` failed
- `2` known-failure cases

Important note:

- this is not a unique-upstream denominator
- it is an expanded curated regression corpus created through many coverage
  loops

### 8.4 Practical Meaning

The system is now meaningfully usable:

- there is a stable CLI binary
- there is a stable benchmark harness
- there is a large curated SQL regression corpus
- there are stable docs and checkpoint records
- the remaining failures are grouped enough to drive planned work

It is not feature-complete, but it is no longer exploratory or shapeless.

---

## 9. ClickBench: Two Different Views of Results

There are two distinct ClickBench result surfaces and both should be understood.

### 9.1 Internal Compatibility Ledger

This is the `bolt-cli` engineering-facing result used for repair planning.

It answers:

- can the query execute through the current stable binary?
- if not, what bucket does it fall into?

This is where the `27/43` compatibility checkpoint comes from.

### 9.2 External Benchmark and Perf Report

There is also a separate benchmark/performance report at:

- [REPORT-20260326.md](/home/zhangxffff/Workspace/ClickBench/bolt-cli/REPORT-20260326.md)

That report is different from the internal compatibility ledger. It records:

- externally orchestrated ClickBench execution
- cross-engine comparison against DuckDB and DataFusion
- performance and `perf` analysis
- the Q35 deep dive

Key numbers from that report:

- Bolt CLI supported `15/43` queries in that benchmarked run
- DuckDB: `43/43`, median sum `18.024s`
- DataFusion: `43/43`, median sum `40.216s`
- Bolt CLI: `15/43`, median sum `878.739s`

On the supported overlap in that report:

- Bolt CLI had `0` wins against DuckDB
- Bolt CLI had `0` wins against DataFusion

The Q35 focused numbers in that report were:

- DuckDB median: `1.223s`
- DataFusion median: `2.549s`
- Bolt CLI median: `47.660s`

The report's main performance conclusion was:

- Bolt CLI was functionally usable only on a subset of ClickBench
- the runtime remained serial in practice for the Q35 example
- the time was dominated by:
  - Parquet/Snappy decode
  - string materialization
  - string-heavy hash aggregation

This external report should therefore be read as a benchmark/perf document, not
as the latest internal compatibility ledger.

---

## 10. Failure Taxonomy

### 10.1 ClickBench Failure Families

The latest stable internal failure taxonomy is:

#### Family A: `missing_column_id`

- queries: `q2,q3,q9,q18,q27,q28,q32`
- count: `7`
- signature:
  `Reason: Missing the column with id '<n>'`
- likely area:
  `bolt/substrait/SubstraitToBoltExpr.cpp`

#### Family B: `parse_type_unsupported`

- queries: `q22,q40,q42`
- count: `3`
- signature:
  `Parsing for Substrait type not supported`
- likely area:
  `bolt/substrait/SubstraitParser.cpp`

#### Family C: `unsupported type conversion from INTEGER to DATE`

- queries: `q38,q39,q41`
- count: `3`
- likely area:
  cast/type conversion across projected or grouped expressions

#### Family D: converter crash `-11`

- queries: `q6,q36,q37`
- count: `3`
- current state:
  unresolved residual after the identity-mapped lazy cast fix

### 10.2 sqllogictest Failure Families

Largest failure combinations:

- `result_mismatch + frontend_gap`: `8435`
- `result_mismatch + runtime_error`: `4973`
- `result_mismatch + pass`: `2424`
- `invalid_json_contract + <none>`: `629`
- `expectation_mismatch + frontend_gap`: `566`
- `result_mismatch + compatibility_gap`: `229`

Interpretation:

- the biggest residual remains frontend/planner compatibility
- runtime mismatches are now the next major body
- `invalid_json_contract` remains a distinct residual bucket and should not be
  collapsed into generic runtime failure

---

## 11. Build and Stability Work

One major theme near the end of the effort was separating:

- source-level checkpoint stability
- binary-level runtime stability

### What Was Fixed on the `bolt` Stable Branch

The later `bolt` stable branch gained compatibility patches for rebuilding:

- `-msse4.2` to keep folly F14 intrinsics mode consistent
- generic / SSE2 CRC32 fallback for `uint64_t`
- generic / SSE2 `GetHalf` widening fallback for `int64_t` and `uint64_t`
- AVX2/BMI2 guards for `BitPackDecoder`
- AVX2 compile options for `bolt_filter`

These made it possible to rebuild `bolt_engine` much farther, which was
necessary to stop relying entirely on historical build artifacts.

### What Is Still Not Fully Stable

A fresh rebuild of `bolt-cli` from the stable source branches still linked but
then crashed on:

```bash
bolt-cli --format json 'SELECT 1'
```

The captured backtrace reached:

- `ConstantExpr`
- `BaseVector::wrapInConstant`

So the current truth is:

- source branches are more stable than before
- recommended runtime binary is still the older stable-binary worktree build

---

## 12. How to Use the Current System

### 12.1 Stable Binary

Use this binary for real work today:

```bash
/home/zhangxffff/.config/superpowers/worktrees/bolt-cli/stable-binary/_build/Release/_build/Release/cpp/bolt-cli
```

### 12.2 Basic Smoke

```bash
bolt-cli --format json 'SELECT 1'
bolt-cli --format json --dump_substrait 'SELECT 1'
```

### 12.3 Querying Local Data

```bash
bolt-cli \
  --format json \
  --table data=/path/to/data.parquet \
  'SELECT * FROM data LIMIT 5'
```

### 12.4 Running ClickBench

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

### 12.5 Running sqllogictest

```bash
cd /home/zhangxffff/.config/superpowers/worktrees/bolt-cli/sqllogictest-loop-sidecar
cargo run --manifest-path rust/Cargo.toml -p bolt_sqllogictest --bin bolt_sqllogictest -- \
  --bolt-cli /home/zhangxffff/.config/superpowers/worktrees/bolt-cli/stable-binary/_build/Release/_build/Release/cpp/bolt-cli \
  --fixture rust/bolt_sqllogictest/fixtures/curated \
  --jobs 12
```

### 12.6 Coverage and Timeout Notes

- sqllogictest runs at file-level parallelism, capped at `12` jobs
- build-heavy commands were standardized on `20` threads
- ClickBench now classifies timeouts explicitly via `--timeout-seconds`

---

## 13. Key Commits and Milestones

### `bolt`

Notable milestones on the stable/clickbench path:

- `1f0dbfb` roadmap framing for `bolt-cli`
- `d343498` foundation skeleton and helper workspace
- `f75115f` editable Conan layout for external consumers
- `9ffc605` expose Substrait support for external CLI consumer
- `7249374` mixed-width arithmetic coercion
- `c3d9192` mixed-width comparator coercion
- `371417a` read projection field mapping
- `ddac2ac` casted read-filter handling
- `bc15ba0` field-reference bounds check
- `37ad5cf` residual `LIKE` handling
- `fe5837f` read projection remap
- `b1e494f` residual read-filter fallback
- `be20efe` preserve row inputs in field refs
- `7c355c1` cast on identity-mapped lazy inputs
- `8e01eac` stable-branch build compatibility fixes

### `bolt-cli`

Notable milestones:

- `4984a35` expand Stage 03 and 04 smoke coverage
- `2080594` refine Stage 03 and 04 reporting
- `8b5e28c` curated sqllogictest corpus + ClickBench contract freeze
- `37f282c` rewrite-layer roadmap
- `87f136b` first coverage loop commit
- long coverage-loop sequence across `query:basic`, `rowsort`, `query:error`,
  and `statement:error`
- `2f37aeb` ClickBench rewrite progress checkpoint
- `ce0ea0e` explicit ClickBench timeout classification
- `a11dd52` aggregate metadata rewrite after projection remap
- `f10cffc` final stability checkpoint
- `a3d0093` detailed March engineering record
- `8f8d094` `bolt-cli` README / operator overview

---

## 14. Current Practical Recommendations

1. For day-to-day usage, use the stable-binary worktree build, not the fresh
   rebuilt main stable branch binary.
2. For ClickBench repair work, attack the remaining failure families in this
   order:
   - `missing_column_id`
   - `parse_type_unsupported`
   - `INTEGER -> DATE`
   - converter `-11`
3. For sqllogictest, keep the sidecar loop running against the stable binary and
   continue using coverage-first selection.
4. Keep external benchmark/perf interpretation separate from internal
   compatibility-ledger interpretation.

---

## 15. Document Map

If you are new to the project, read in this order:

1. this document:
   [2026-03-complete-history-and-status.md](/home/zhangxffff/Workspace/bolt-cli/docs/roadmap/2026-03-complete-history-and-status.md)
2. checkpoint:
   [final-stability-checkpoint-2026-03-26.md](/home/zhangxffff/Workspace/bolt-cli/docs/roadmap/final-stability-checkpoint-2026-03-26.md)
3. engineering record:
   [2026-03-engineering-record.md](/home/zhangxffff/Workspace/bolt-cli/docs/roadmap/2026-03-engineering-record.md)
4. current status:
   [current-context.md](/home/zhangxffff/Workspace/bolt-cli/docs/roadmap/current-context.md)
5. ClickBench benchmark/perf report:
   [REPORT-20260326.md](/home/zhangxffff/Workspace/ClickBench/bolt-cli/REPORT-20260326.md)

This set should be enough for a future reader to understand both what was built
and what still remains.
