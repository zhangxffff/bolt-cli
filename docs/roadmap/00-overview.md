# Bolt CLI Roadmap Overview

## Summary
This repo is now the implementation host for Bolt CLI. The `bolt` monorepo keeps the execution engine, Substrait converter, and Conan package; this repo owns the CLI binary, Rust/DataFusion helper, roadmap docs, ClickBench, sqllogictest, and optional catalog work.

The stage order stays locked as `00 -> 01 -> 02 -> (03 and 04 in parallel) -> 05 -> 06`, with optional catalog work in `07`.

## Repo Boundary
- This repo owns:
  - `cpp/cli` for the CLI binary and later execution/runtime wiring.
  - `cpp/tests` for CLI-scoped tests.
  - `rust/bolt_datafusion_frontend` for the Rust planner helper.
  - `docs/roadmap` for roadmap, interface, and design docs.
- `bolt` owns:
  - `bolt::bolt_engine` and its public headers.
  - `Substrait -> Bolt` conversion.
  - execution core, connectors, vectors, and engine packaging.
- The cross-repo contract is tracked in [Bolt Dependency Boundary](./bolt-dependency-boundary.md).

## Stage Order
- `00`: repo split, ownership lock, and documentation migration.
- `01`: standalone foundation in this repo, still stubbed but buildable through Conan + CMake + Cargo.
- `02`: MVP query path, explicit `--table`, Rust planner, Substrait validation, and Bolt execution.
- `03`: ClickBench harness and compatibility ledger.
- `04`: sqllogictest runner and CI.
- `05`: daily-devex and format expansion.
- `06`: agent and automation surface.
- `07`: optional catalog and metastore support.

## Current Layout
- `cpp/cli`
- `cpp/tests`
- `rust/bolt_datafusion_frontend`
- `docs/roadmap`
- `scripts`

## Execution Status
| Step | Status | Owner | Notes | Next Action |
| --- | --- | --- | --- | --- |
| 0.1 | done | roadmap-docs | Migrated the roadmap tree from `bolt/doc/bolt-cli-plan` into `docs/roadmap`. | keep links and paths aligned with the new repo |
| 0.2 | done | cli-foundation | Rehosted the Stage `01` stub into a standalone repo with root `CMakeLists.txt`, `conanfile.py`, local `cpp/` layout, Rust helper build wiring, and passing stub verification. | unlock `02` |
| 0.3 | in_progress | cli-mvp | Stage `02` has started in this repo with the first helper-contract slice: repeatable `--table`, structured helper request/response, and real subprocess invocation. | continue with DataFusion planning, compatibility validation, and Bolt runtime wiring |
| 0.4 | done | roadmap-docs | Repo-split ownership, dependency boundary, optional catalog plan, and standalone verification evidence are now tracked in this repo. | keep evidence current as implementation lands |

## Key References
- [Foundation Build And Protocol](./01-foundation-build-and-protocol.md)
- [MVP Query Path](./02-mvp-query-path.md)
- [Bolt CLI Argument Interface](./bolt-cli-argument-interface.md)
- [Substrait Compatibility Layer Plan](./substrait-compatibility-layer.md)
- [Bolt Dependency Boundary](./bolt-dependency-boundary.md)
- [Optional Catalog And Metastore](./07-optional-catalog-and-metastore.md)

## Decision Log
- Keep `bolt` changes minimal and packaging-oriented.
- Keep the CLI binary out of the `bolt` monorepo from this point forward.
- Keep DataFusion in the Rust helper side of this repo, not in the `bolt` Conan package.
- Preserve the existing stage order instead of inventing a new repo-split-specific roadmap.

## Blockers
- No active Stage `00` blockers remain.
- Historical note: repo split verification required a small `bolt` Conan editable fix so external consumers can resolve `bolt_engine` from `_build/<BuildType>/bolt`.

## Exit Criteria
- This repo builds a stub `bolt-cli` and its Rust helper against `bolt` through Conan.
- The roadmap, argument contract, and Substrait compatibility design all point to this repo as the implementation host.
- Stage `02` can start here without moving code back into `bolt`.
