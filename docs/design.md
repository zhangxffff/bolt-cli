# Bolt CLI: Rust-First Architecture

## Overview

Bolt CLI is a SQL execution tool that bridges DataFusion SQL planning with the Bolt runtime engine. It takes a SQL statement and optional table bindings, plans the query via DataFusion, converts the plan to Substrait, rewrites it for Bolt compatibility, validates it, executes it via the Bolt engine, and formats the output.

## Architecture

```
Rust binary (bolt-cli)  ← single statically-linked binary
├── CLI parsing (clap)
├── SQL → LogicalPlan → Substrait (DataFusion)
├── Substrait plan rewriting (Rust)
├── Compatibility validation (Rust)
├── FFI call → C++ thin wrapper (statically linked)
│   └── bolt_runtime_ffi.cpp (~450 lines)
│       ├── Substrait bytes → Bolt plan → execute
│       └── Return Arrow RecordBatches via Arrow C Data Interface
├── Output formatting (Rust, Arrow RecordBatch → table/json)
└── Structured error handling & JSON response (Rust)
```

Rust owns the CLI, planning, Substrait rewriting, compatibility validation, output formatting, and error handling. C++ is confined to a single FFI wrapper file (~450 lines) that calls the Bolt engine APIs which cannot be replaced.

## Crates

| Crate | Type | Purpose |
|-------|------|---------|
| `bolt_cli` | binary + library | CLI entry point, pipeline orchestration, output formatting |
| `bolt_frontend` | library | DataFusion planning, Substrait rewriting, compatibility validation |
| `bolt_runtime` | library | FFI bindings to C++ Bolt engine, returns Arrow RecordBatch |
| `bolt_sqllogictest` | binary | Test runner for .slt fixtures, uses bolt_cli as library |

## Pipeline

```
SQL + table bindings
  → bolt_frontend::plan_sql()         DataFusion: parse, optimize, convert to Substrait
  → bolt_frontend::rewrite_plan()     Rewrite Substrait for Bolt compatibility
  → bolt_frontend::validate_plan()    Check only supported relations are used
  → bolt_runtime::execute_plan()      FFI to C++: Substrait → Bolt plan → execute → Arrow
  → output::format()                  Arrow RecordBatch → table or JSON output
```

## FFI Boundary

The C++ FFI layer (`cpp/ffi/bolt_runtime_ffi.h`) exposes three C-ABI functions:

- `bolt_runtime_init()` — one-time Bolt engine setup
- `bolt_execute_plan(plan_bytes, tables)` — execute Substrait plan, return Arrow batches
- `bolt_result_free(result)` — release resources

Results cross the FFI boundary via the Arrow C Data Interface (`ArrowSchema`/`ArrowArray` structs), enabling zero-copy columnar data exchange.

## Substrait Rewriting

The rewrite module (`bolt_frontend/src/rewrite/`) transforms Substrait plans for Bolt compatibility. All rewriting operates post-Substrait on protobuf types.

| Module | Responsibility |
|--------|---------------|
| `extensions.rs` | Collect/assign/deduplicate extension function anchors |
| `functions.rs` | Name canonicalization (add→plus, etc.), scalar normalization, date_part transform |
| `aggregates.rs` | Materialize grouping/args, annotate signatures, set aggregation phases |
| `types.rs` | Type inference, coercion (integral/string/fp64), output type annotation |
| `relations.rs` | Relation tree traversal, projection remapping, read normalization |

## Error Handling

Errors are categorized at their source with no heuristic inference:

| Error Variant | JSON Category | Source |
|--------------|---------------|--------|
| `CliError::Planning` | `frontend_gap` | DataFusion planning failure |
| `CliError::Protocol` | `protocol_error` | Serialization/protocol failure |
| `CliError::CompatibilityGap` | `compatibility_gap` | Unsupported Substrait relations |
| `CliError::Runtime` | `runtime_error` | Bolt engine execution failure |

## Build

```bash
make build    # conan → cmake → cargo → single binary
make test     # cargo test --workspace
```

The build produces a single statically-linked binary at `rust/target/release/bolt-cli`. All C++ dependencies (Bolt engine, Folly, protobuf) are linked statically. Only system libraries remain dynamic.

## Usage

```bash
bolt-cli "SELECT 1"
bolt-cli "SELECT value FROM data" --table data=/path/to/data.parquet
bolt-cli "SELECT count(*) FROM t" --table t=file.parquet --format json
bolt-cli "SELECT 1" --dump_substrait
```
