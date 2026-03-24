# Bolt CLI Argument Interface

## Summary
This document is the single source of truth for the `bolt-cli` command-line interface exposed by this repo.

The contract is versioned by roadmap stage:
- Stage `01`: original foundation interface
- Stage `02`: current in-progress MVP query interface
- Stage `07`: optional future catalog-oriented additions

Unless a flag is listed under "Current Implemented Interface", it must not be described as available in the current binary.

## Current Implemented Interface
The current binary behavior is defined by `cpp/cli/Main.cpp` and `cpp/cli/CliRunner.cpp`.

### Usage
```bash
bolt-cli "<sql>" \
  [--table <name>=<path> ...] \
  [--format table|json] \
  [--dump_substrait] \
  [--datafusion_frontend_binary <path>]
```

### Positional Arguments
| Argument | Required | Meaning |
| --- | --- | --- |
| `sql` | yes | Single SQL string passed as one positional argument |

Rules:
- Exactly one positional SQL argument is accepted.
- Missing SQL is an error.
- Extra positional arguments after SQL are an error.
- Interactive shell mode is not supported.
- File-based SQL input is not supported.

### Current Flags
| Flag | Type | Default | Current Status | Meaning |
| --- | --- | --- | --- | --- |
| `--table` | repeatable string | none | implemented in Stage `02` request slice | Explicit table binding in the form `<name>=<path>` |
| `--format` | string | `table` | implemented | Output mode. Supported values: `table`, `json` |
| `--dump_substrait` | bool | `false` | implemented | Preserve helper-side Substrait JSON while still attaching runtime execution results when the plan is supported |
| `--datafusion_frontend_binary` | string | empty | implemented | Override the Rust helper binary path |

### Current Output Semantics
- The current binary invokes the Rust helper through a subprocess.
- The helper receives structured JSON with `version`, `sql`, `dump_substrait`, and `tables`.
- `--format json` now prints the helper response augmented with runtime fields when execution succeeds:
  - `runtime`
  - `schema`
  - `rows`
  - `row_count`
- The current planner response includes:
  - `status`
  - `planner`
  - `message`
  - `request`
  - `logical_plan`
  - `substrait_plan_base64`
  - `substrait_plan_json` when `--dump_substrait` is enabled
- `--format table` now prints deterministic row strings, one row per line.
- Successful runs exit with code `0`.
- Unsupported format is a user error.
- Unsupported but recognized plans return structured JSON with:
  - `status=error`
  - `category=compatibility_gap`
  - `diagnostics`
- Runtime failures return structured JSON with:
  - `status=error`
  - `category=runtime_error`
- Helper contract violations after JSON parsing but before runtime execution, such as invalid `substrait_plan_base64` or unparsable Substrait bytes, return structured JSON with:
  - `status=error`
  - `category=protocol_error`
- Helper binary resolution supports:
  - explicit override from `--datafusion_frontend_binary`
  - build-path fallback
  - installed-layout fallback under `libexec/bolt-cli/bolt_datafusion_frontend`

## Stage `02` Remaining MVP Work
### Target Usage
```bash
bolt-cli "<sql>" \
  --table <name>=<path> \
  [--table <name>=<path> ...] \
  [--format table|json] \
  [--dump_substrait]
```

### Remaining Work
| Item | Status | Meaning |
| --- | --- | --- |
| DataFusion planning | done for no-table + Parquet | Convert SQL plus explicit table bindings into Substrait |
| compatibility diagnostics | done for the first supported rel set | Validate unsupported features before calling into `bolt`; aggregate is intentionally reported as `compatibility_gap` |
| runtime execution | done for no-table + single-table Parquet MVP paths | Convert Substrait through `bolt` and execute queries |
| deterministic output freeze | in_progress | Keep `json` and row-string `table` output stable enough for `03` and `04` without widening Stage `02` scope |
| Stage `02` close-out tests | in_progress | Keep only the targeted positive and negative cases needed to freeze the Parquet-only MVP |

Rules still locked for Stage `02`:
- `--table` is repeatable.
- Only explicit table binding is supported for the MVP, and the current runtime uses it both for planner registration and to rewrite DataFusion `namedTable` scans into `local_files`.
- Local Parquet files now have a working planner path.
- ORC remains unresolved in the current DataFusion helper path and is explicitly deferred beyond the Stage `02` close-out boundary.
- Aggregate is not part of the current declared support surface; it is expected to fail early with `category=compatibility_gap` and code `unsupported_rel.aggregate`.
- DDL, interactive shell behavior, and implicit directory discovery remain out of scope.

### Locked JSON Direction
Stage `02` JSON output is now expected to stay machine-readable and deterministic, including:
- status
- schema
- rows
- row_count
- error
- compatibility diagnostics when validation fails

## Deferred And Optional Interface Additions
### Deferred Beyond Stage `02`
- `--dump_substrait_json`
- `--explain`
- `--memory-profile`
- additional output modes such as `csv` or `arrow`

### Optional Stage `07` Catalog Additions
Potential additions under the optional stage include:
- `--data-root`
- named dataset resolution
- optional catalog selectors
- optional external catalog connection flags

## Source Of Truth
- Current implementation: `cpp/cli/Main.cpp`, `cpp/cli/CliRunner.h`, `cpp/cli/CliRunner.cpp`
- Stage `01` foundation: `docs/roadmap/01-foundation-build-and-protocol.md`
- Stage `02` planned query expansion: `docs/roadmap/02-mvp-query-path.md`
- Shared Substrait behavior: `docs/roadmap/substrait-compatibility-layer.md`
- Optional future catalog work: `docs/roadmap/07-optional-catalog-and-metastore.md`
