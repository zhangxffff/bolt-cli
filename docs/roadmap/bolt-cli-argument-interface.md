# Bolt CLI Argument Interface

## Summary
This document is the single source of truth for the `bolt-cli` command-line interface exposed by this repo.

The contract is versioned by roadmap stage:
- Stage `01`: current implemented foundation interface
- Stage `02`: planned MVP query interface
- Stage `07`: optional future catalog-oriented additions

Unless a flag is listed under "Current Implemented Interface", it must not be described as available in the current binary.

## Current Implemented Interface
The current binary behavior is defined by `cpp/cli/Main.cpp` and `cpp/cli/CliRunner.cpp`.

### Usage
```bash
bolt-cli "<sql>" \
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
| `--format` | string | `table` | implemented | Output mode. Supported values: `table`, `json` |
| `--dump_substrait` | bool | `false` | implemented | Dump Substrait output when available; currently emits the foundation stub output |
| `--datafusion_frontend_binary` | string | empty | implemented | Override the Rust helper binary path |

### Current Output Semantics
- `--format table` prints the foundation stub text output.
- `--format json` prints structured JSON stub output.
- Successful runs exit with code `0`.
- Unsupported format is a user error.
- Helper binary resolution supports:
  - explicit override from `--datafusion_frontend_binary`
  - build-path fallback
  - installed-layout fallback under `libexec/bolt-cli/bolt_datafusion_frontend`

## Stage `02` Planned MVP Interface
### Planned Usage
```bash
bolt-cli "<sql>" \
  --table <name>=<path> \
  [--table <name>=<path> ...] \
  [--format table|json] \
  [--dump_substrait]
```

### Planned Additions
| Flag | Type | Planned Status | Meaning |
| --- | --- | --- | --- |
| `--table` | repeatable string | planned for Stage `02` | Explicit table binding in the form `<name>=<path>` |

Rules planned for Stage `02`:
- `--table` is repeatable.
- Only explicit table binding is supported for the MVP.
- Local Parquet and ORC files are in scope.
- DDL, interactive shell behavior, and implicit directory discovery remain out of scope.

### Planned JSON Direction
Stage `02` JSON output should move from stub-only fields to deterministic machine-readable execution results, including:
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
