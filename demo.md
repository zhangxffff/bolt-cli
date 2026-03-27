# Demo Template

## Name

Bolt CLI — 基于 Bolt 的轻量级分析引擎 CLI

## Link to Idea

- [Bolt CLI — 基于 Bolt 的轻量级分析引擎 CLI](<idea-link>)

## Link to Repository

- https://github.com/zhangxffff/bolt-cli
- https://github.com/zhangxffff/ClickBench.git

## Presentation Content

### 1. What problem this work solves

Bolt already had a strong execution engine, but it lacked a lightweight,
developer-facing SQL surface. The main alternatives were unsatisfactory:

- Spark was too heavy for fast inner-loop debugging.
- External engines like DuckDB were convenient, but they did not validate Bolt.
- Engine-side unit tests were precise, but they were not a real SQL workflow.

Bolt CLI closes that gap by providing a repeatable path:

`SQL -> DataFusion -> Substrait -> bolt-cli rewrite -> Bolt -> results`

### 2. Why this became a separate repository

This work started inside `bolt`, but the ownership boundary became clear:

- `bolt` should stay focused on engine execution and canonical Substrait support.
- `bolt-cli` should own the user-facing SQL workflow, DataFusion integration,
  compatibility rewrites, harnesses, and operator docs.

That split made the architecture cleaner and made the compatibility layer easier
to iterate on without widening the engine contract silently.

### 3. Core architecture

The system is intentionally split by responsibility:

```text
                           +----------------------+
                           |      User SQL        |
                           |  CLI request / args  |
                           +----------+-----------+
                                      |
                                      v
                    +-----------------+-----------------+
                    |         bolt-cli C++ layer        |
                    | request handling / helper client  |
                    | validator / rewrite / runtime glue|
                    +-----------------+-----------------+
                                      |
                                      v
                    +-----------------+-----------------+
                    |        Rust helper (DataFusion)   |
                    |  SQL planning / Substrait export  |
                    |     sqllogictest-side planning    |
                    +-----------------+-----------------+
                                      |
                                      v
                    +-----------------+-----------------+
                    |        Substrait plan boundary    |
                    |   DataFusion shape -> rewritten   |
                    |    Bolt-compatible Substrait      |
                    +-----------------+-----------------+
                                      |
                                      v
                    +-----------------+-----------------+
                    |             bolt engine           |
                    |  Substrait converter / execution  |
                    | connector runtime / expressions   |
                    +-----------------+-----------------+
                                      |
                                      v
                           +----------+-----------+
                           |       Query result   |
                           |  json / table output |
                           +----------------------+
```

```text
Ownership boundary

bolt-cli : SQL -> DataFusion -> helper protocol -> rewrite -> validation
bolt     : compatible Substrait -> plan conversion -> execution
```

```text
Validation sidecars

ClickBench harness    -> realistic analytical workload
sqllogictest runner   -> broad compatibility growth loop
```

### 4. What was implemented

This project is no longer a stub. The implemented system can be read as a
layered capability map:

```text
+--------------------------------------------------------------+
| User-facing surface                                          |
| bolt-cli binary | --table | --dump_substrait | json | table  |
+--------------------------------------------------------------+
| Planning and compatibility                                   |
| Rust/DataFusion helper | Substrait export | validator         |
| rewrite / lowering | stable diagnostics                      |
+--------------------------------------------------------------+
| Execution                                                    |
| Bolt runtime glue | Bolt engine | table bindings             |
| connector-backed local file reads                            |
+--------------------------------------------------------------+
| Validation and operations                                    |
| ClickBench harness | sqllogictest runner | coverage loops    |
| machine-readable ledgers | CI smoke path                     |
+--------------------------------------------------------------+
| Documentation and project memory                             |
| roadmap docs | checkpoint docs | archive docs                |
+--------------------------------------------------------------+
```

### 5. Main engineering strategy

The engineering strategy had two complementary tracks:

```text
Track A: sqllogictest coverage-first loop

scan corpus
   |
   v
pick high-yield pattern
   |
   v
add minimum support
   |
   v
measure +pass / +runnable
   |
   v
record zero-gain fronts
   |
   v
repeat
```

```text
Track B: ClickBench ledger-driven repair

run full corpus
   |
   v
group failures into families
   |
   v
patch rewrite or bolt runtime
   |
   v
rerun full corpus
   |
   v
reclassify remaining gaps
```

This was the key shift:

```text
old approach: feature-first
  -> spend too long polishing narrow behavior

new approach: coverage-first
  -> attack the highest-yield pattern first
  -> measure the gain
  -> stop when the front goes zero-gain
```

That change was a major reason coverage grew meaningfully.

At the documented checkpoint, the expanded DataFusion sqllogictest corpus stood
at:

- `12,643` matched / passed cases
- `17,262` not-yet-passing cases

That is important because it shows the project is no longer at the prototype
stage. It already has a large, measured compatibility surface with clear
remaining work.

The not-yet-passing sqllogictest cases were further classified so the next
work fronts were easier to prioritize:

- `8,435` `result_mismatch + frontend_gap`
- `4,973` `result_mismatch + runtime_error`
- `2,424` `result_mismatch + pass`
- `629` `invalid_json_contract`

In this terminology:

- `frontend_gap` means the SQL did not become a Bolt-compatible executable plan.
- `runtime_error` means the query reached execution but failed inside Bolt.
- `result_mismatch` means the query executed but the observed result did not
  match the expected sqllogictest result.
- `invalid_json_contract` means `bolt-cli` did not return the stable structured
  JSON response that the runner expects.

ClickBench was handled differently. It was not treated as a broad coverage
surface, but as a focused engine-validation surface.

At the documented stable checkpoint, the ClickBench corpus stood at:

- `27` passed queries
- `16` not-yet-passing queries
  - `13` `runtime_gap`
  - `3` `converter_gap`

That result matters because it shows the project already moved beyond synthetic
smoke validation and can execute a meaningful share of a realistic analytical
workload end to end.

In this terminology:

- `runtime_gap` means the query made it through planning and conversion, but
  failed during Bolt-side execution or runtime expression handling.
- `converter_gap` means the query failed earlier, while translating the
  rewritten Substrait plan into Bolt's executable plan representation.

The latest single-thread ClickBench comparison also gives a useful performance
snapshot for the currently supported query set:

- supported ClickBench queries increased from `15/43` to `27/43`
- the median sums below are computed only on the `27` queries where Bolt CLI
  returned successful results, not on the full `43`-query corpus
- on that Bolt-supported `27`-query set:
  - DuckDB single-thread median sum: `45.415s`
  - DataFusion single-thread median sum: `135.800s`
  - Bolt CLI median sum: `203.599s`

That means Bolt CLI is still behind DuckDB single-thread on all currently
supported ClickBench queries, but it already beats single-thread DataFusion on
part of the supported set.

Supported-query summary against single-thread DuckDB and DataFusion:

| Query | DuckDB 1T median | DataFusion 1T median | Bolt CLI median | Bolt/DuckDB | Bolt/DataFusion | Note |
| --- | ---: | ---: | ---: | ---: | ---: | --- |
| Q1 | `0.001s` | `0.001s` | `38.502s` | `38502.00x` | `38502.00x` | slower |
| Q2 | `0.015s` | `0.095s` | `0.442s` | `29.47x` | `4.65x` | slower |
| Q5 | `1.733s` | `2.061s` | `3.031s` | `1.75x` | `1.47x` | slower |
| Q6 | `1.869s` | `3.457s` | `3.653s` | `1.95x` | `1.06x` | slower |
| Q8 | `0.021s` | `0.098s` | `0.455s` | `21.67x` | `4.64x` | slower |
| Q9 | `2.039s` | `2.466s` | `4.023s` | `1.97x` | `1.63x` | slower |
| Q11 | `0.465s` | `0.684s` | `1.123s` | `2.42x` | `1.64x` | slower |
| Q12 | `0.518s` | `0.767s` | `1.369s` | `2.64x` | `1.78x` | slower |
| Q13 | `1.611s` | `2.965s` | `3.263s` | `2.03x` | `1.10x` | slower |
| Q14 | `2.585s` | `3.963s` | `5.284s` | `2.04x` | `1.33x` | slower |
| Q15 | `1.694s` | `2.912s` | `3.605s` | `2.13x` | `1.24x` | slower |
| Q16 | `1.895s` | `2.258s` | `3.241s` | `1.71x` | `1.44x` | slower |
| Q17 | `3.879s` | `5.100s` | `6.798s` | `1.75x` | `1.33x` | slower |
| Q18 | `3.760s` | `5.034s` | `6.274s` | `1.67x` | `1.25x` | slower |
| Q20 | `0.016s` | `0.255s` | `0.333s` | `20.81x` | `1.31x` | slower |
| Q21 | `2.773s` | `6.207s` | `5.351s` | `1.93x` | `0.86x` | **faster than DataFusion** |
| Q22 | `2.347s` | `7.989s` | `6.772s` | `2.89x` | `0.85x` | **faster than DataFusion** |
| Q24 | `0.281s` | `48.642s` | `37.450s` | `133.27x` | `0.77x` | **faster than DataFusion** |
| Q25 | `0.048s` | `2.411s` | `2.382s` | `49.62x` | `0.99x` | **faster than DataFusion** |
| Q26 | `0.693s` | `1.925s` | `1.746s` | `2.52x` | `0.91x` | **faster than DataFusion** |
| Q27 | `0.045s` | `2.435s` | `2.376s` | `52.80x` | `0.98x` | **faster than DataFusion** |
| Q30 | `0.148s` | `2.111s` | `26.731s` | `180.61x` | `12.66x` | slower |
| Q31 | `1.613s` | `3.396s` | `3.703s` | `2.30x` | `1.09x` | slower |
| Q32 | `2.004s` | `3.677s` | `4.159s` | `2.08x` | `1.13x` | slower |
| Q34 | `5.268s` | `10.947s` | `13.345s` | `2.53x` | `1.22x` | slower |
| Q35 | `6.188s` | `10.897s` | `13.381s` | `2.16x` | `1.23x` | slower |
| Q36 | `1.906s` | `3.047s` | `4.807s` | `2.52x` | `1.58x` | slower |

### 6. Current stable usage

Use a validated `bolt-cli` binary, for example:

```bash
bolt-cli
```

Smoke commands:

```bash
bolt-cli --format json 'SELECT 1'
bolt-cli --format json --dump_substrait 'SELECT 1'
```

Querying local data:

```bash
bolt-cli \
  --format json \
  --table data=<data-parquet-path> \
  'SELECT * FROM data LIMIT 5'
```

### 7. Why this work matters

This project gives Bolt a real developer entry point:

- faster than Spark for one-query validation
- closer to Bolt semantics than external engines
- scriptable for CI and LLM-driven workflows
- broad enough to support compatibility campaigns instead of one-off manual
  checks

In practice, Bolt CLI became:

- a SQL debugger
- a compatibility harness
- a benchmark driver
- a stable machine-readable surface for automation

### 8. Where to read more

- [README](https://github.com/zhangxffff/bolt-cli/blob/stable/20260326-checkpoint/README.md)
- [Current Context](https://github.com/zhangxffff/bolt-cli/blob/stable/20260326-checkpoint/docs/roadmap/current-context.md)
- [Final Stability Checkpoint](https://github.com/zhangxffff/bolt-cli/blob/stable/20260326-checkpoint/docs/roadmap/final-stability-checkpoint-2026-03-26.md)
- [Complete History and Status Archive](https://github.com/zhangxffff/bolt-cli/blob/stable/20260326-checkpoint/docs/roadmap/2026-03-complete-history-and-status.md)
