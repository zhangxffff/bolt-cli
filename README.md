# bolt-cli

A SQL execution tool that bridges DataFusion SQL planning with the Bolt runtime engine.

Rust-first architecture: Rust owns CLI, planning, Substrait rewriting, and output formatting. C++ provides a thin FFI layer (~450 lines) for Bolt engine execution, returning results via the Arrow C Data Interface.

## Build

```bash
make build
```

This runs three steps:
1. `conan install` — resolve Bolt engine C++ dependency (static)
2. `cmake build` — compile `libolt_runtime_ffi.a`
3. `cargo build` — compile Rust workspace, link everything into a single binary

Output: `rust/target/release/bolt-cli`

## Usage

```bash
bolt-cli "SELECT 1"
bolt-cli "SELECT value FROM data" --table data=/path/to/data.parquet
bolt-cli "SELECT count(*) FROM t" --table t=file.parquet --format json
bolt-cli "SELECT 1" --dump_substrait
```

## Test

```bash
make test
```

## Architecture

See [docs/design.md](docs/design.md).
