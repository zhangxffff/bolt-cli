# Bolt CLI

Bolt CLI is a lightweight, developer-facing SQL entry point for the Bolt
engine. It exists to shorten the feedback loop for Bolt development: plan SQL
with DataFusion, lower it through Substrait, execute it with Bolt, and return
deterministic output that can be consumed by humans, CI jobs, and LLM-driven
tooling.

## Motivation

Bolt already has strong engine-side foundations, but interactive SQL validation
through the full Spark path is too heavy for inner-loop development. The common
alternatives are also incomplete:

- Spark provides fidelity, but startup, plugin loading, and Catalyst make
  "try one query" workflows slow.
- External engines such as DuckDB are convenient, but they do not validate
  Bolt behavior.

Bolt CLI closes that gap. It provides a standard, scriptable interface:

```text
SQL
  -> DataFusion frontend
  -> Substrait plan
  -> rewrite + compatibility checks
  -> Bolt runtime
  -> structured results
```

That interface is meant for more than manual testing. It makes Bolt
development LLM-friendly:

- run regression suites and feed failures into automated triage
- compare results across engines
- benchmark ClickBench queries without Spark startup noise
- dump Substrait plans and diagnose rewrite/runtime issues quickly

## What Exists Today

This repo is already beyond the original foundation stub. The current
implementation includes:

- a C++ `bolt-cli` binary under `cpp/cli`
- a Rust/DataFusion frontend helper under `rust/bolt_datafusion_frontend`
- a Substrait rewrite layer under `cpp/substrait_rewrite`
- a compatibility validator under `cpp/substrait_compat`
- a Bolt-backed execution runtime under `cpp/runtime`
- deterministic `table` and `json` output modes
- repeatable `--table name=path` bindings for local files
- `--dump_substrait` for helper-side plan inspection
- a ClickBench harness under `benchmarks/clickbench`
- a sqllogictest runner under `rust/bolt_sqllogictest`

Current roadmap status:

- Stage 02, the first real query-path MVP, is complete.
- Stage 03, ClickBench integration and repair loops, is in progress.
- Stage 04, sqllogictest integration and coverage growth, is in progress.

For the detailed status snapshot, see:

- `docs/roadmap/current-context.md`
- `docs/roadmap/final-stability-checkpoint-2026-03-26.md`

## Current CLI Surface

The implemented command shape is:

```bash
bolt-cli "<sql>" \
  [--table <name>=<path> ...] \
  [--format table|json] \
  [--dump_substrait] \
  [--datafusion_frontend_binary <path>]
```

Today the repo is optimized for one-shot execution and automation:

- exactly one SQL statement is passed as a positional argument
- `--table` binds logical table names to local files explicitly
- `--format table` prints deterministic row strings, one row per line
- `--format json` returns machine-readable planner and runtime output
- `--dump_substrait` preserves helper-side Substrait JSON in the response

The current user-facing contract is intentionally narrow:

- no interactive shell
- no file-based SQL input
- no implicit catalog or directory discovery
- the documented MVP surface is still Parquet-first
- full SQL compatibility remains an active ClickBench and sqllogictest effort

## Build

This repo depends on the `bolt` engine through Conan. A typical local setup is:

```bash
conan editable add /path/to/bolt --name=bolt --version=main --user=local --channel=dev
conan install . -of _build/Release -s build_type=Release --build=missing
cmake --preset conan-release
cmake --build _build/Release/_build/Release --target bolt_cli -- -j2
```

Build prerequisites:

- CMake 3.26+
- Conan 2
- a local `bolt/main@local/dev` package or editable checkout
- Rust toolchain with `cargo`

The Rust helper is built as part of the CMake target and lives under the same
build tree.

## Quick Start

Run a no-table query:

```bash
./_build/Release/_build/Release/cpp/bolt-cli --format json 'SELECT 1'
```

Example response shape:

```json
{
  "status": "ok",
  "planner": "datafusion-substrait",
  "runtime": "bolt",
  "schema": "ROW<n1_0:BIGINT>",
  "row_count": 1,
  "rows": ["{1}"]
}
```

Dump the helper-side Substrait plan:

```bash
./_build/Release/_build/Release/cpp/bolt-cli \
  --format json \
  --dump_substrait \
  'SELECT 1'
```

Query a local Parquet file through an explicit table binding:

```bash
./_build/Release/_build/Release/cpp/bolt-cli \
  --format json \
  --table data=/path/to/data.parquet \
  'SELECT * FROM data LIMIT 5'
```

## Automation Workflows

The main point of Bolt CLI is not just convenience. It is a stable execution
surface for repeatable automation.

### sqllogictest

Run curated sqllogictest fixtures and emit a machine-readable report:

```bash
cargo run --manifest-path rust/Cargo.toml -p bolt_sqllogictest \
  --bin bolt_sqllogictest -- \
  --bolt-cli /path/to/bolt-cli \
  --fixture rust/bolt_sqllogictest/fixtures/curated \
  --jobs 12
```

### ClickBench

Run the ClickBench harness and emit a ledger for later comparison or LLM
analysis:

```bash
python3 benchmarks/clickbench/clickbench.py \
  --corpus-mode full \
  --upstream-query-dir /path/to/datafusion/benchmarks/queries/clickbench/queries \
  run \
  --bolt-cli /path/to/bolt-cli \
  --dataset /path/to/hits.parquet \
  --all \
  --timeout-seconds 60 \
  --output /tmp/clickbench-ledger.json
```

These tools keep planner failures, compatibility gaps, runtime failures, and
protocol issues distinct enough for downstream scripts or LLMs to reason about.

## Repo Layout

- `cpp/cli`: C++ CLI entrypoint and helper client
- `cpp/runtime`: Bolt-backed execution runtime
- `cpp/substrait_rewrite`: DataFusion-to-Bolt rewrite and lowering fixes
- `cpp/substrait_compat`: compatibility diagnostics and validation
- `cpp/tests`: CLI, runtime, validator, and rewrite tests
- `rust/bolt_datafusion_frontend`: SQL planning helper
- `rust/bolt_sqllogictest`: sqllogictest runner and fixtures
- `benchmarks/clickbench`: ClickBench harness and query manifests
- `docs/roadmap`: implementation roadmap, status, and stable checkpoints

## Known-Good Reference

If your local workspace is mid-refactor or you need a verified snapshot, use
`docs/roadmap/final-stability-checkpoint-2026-03-26.md` as the reference for:

- recommended `bolt` and `bolt-cli` source checkpoints
- a validated binary path
- a documented sqllogictest status snapshot
- a documented ClickBench status snapshot

## Roadmap References

- `docs/roadmap/00-overview.md`
- `docs/roadmap/01-foundation-build-and-protocol.md`
- `docs/roadmap/02-mvp-query-path.md`
- `docs/roadmap/03-clickbench-and-compatibility.md`
- `docs/roadmap/04-sqllogictest-and-ci.md`
- `docs/roadmap/07-optional-catalog-and-metastore.md`
