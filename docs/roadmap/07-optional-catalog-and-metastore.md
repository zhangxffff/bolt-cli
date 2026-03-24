# Optional Catalog And Metastore

## Summary
Stage `07` is an optional follow-on stage for catalog-oriented query entrypoints after the core CLI roadmap is complete. It is intentionally out of the main delivery path and must not block Stages `02` through `06`.

This stage exists for cases where explicit `--table name=path` bindings become too limiting for daily developer workflows or external data environments.

## Scope Locked
- Keep this stage optional and out of the core milestone chain.
- Add catalog-style resolution only after the core CLI contract, compatibility diagnostics, benchmark path, and sqllogictest path are stable.
- Support local and external catalog use cases without forcing ClickBench or the MVP path to depend on them.
- Keep benchmark-specific setup out of this stage.
- Do not merge catalog logic into the shared Substrait compatibility layer.

## Step Breakdown
1.1 Define the minimum local catalog experience, including optional `--data-root` or named dataset resolution, without breaking the explicit `--table` path.
1.2 Decide whether lightweight local catalog support belongs in the Rust helper, a separate metadata layer, or a thin wrapper above the helper.
1.3 Evaluate external catalog support boundaries for Hive Metastore and Iceberg.
1.4 Add structured catalog resolution errors distinct from Substrait compatibility diagnostics.
1.5 Keep ClickBench independent so benchmark harnesses continue to manage their own dataset and view setup.
1.6 Document the exact user-facing contract, examples, and non-goals.

## Execution Status
| Field | Value |
| --- | --- |
| Status | not_started |
| Owner | cli-catalog-optional |
| Write Scope | `docs/roadmap/07-optional-catalog-and-metastore.md`; future catalog glue in this repo |
| Dependencies | `06`; optional after core roadmap completion |
| Started At | TBD |
| Last Updated At | 2026-03-24 UTC |
| Completed At | TBD |
| Changed Files | none yet |
| Commands Run | none yet |
| Verification Result | not run |
| Review Result | pending |
| Next Action | keep this stage parked until the core roadmap is complete |

## Evidence And Verification
- Stage `02` locks the MVP to explicit `--table name=path` bindings and a local Parquet-first execution path.
- Stage `03` keeps ClickBench dataset setup inside a benchmark harness.
- The shared compatibility design in [Substrait Compatibility Layer Plan](./substrait-compatibility-layer.md) starts only after a Substrait plan already exists.

## Exit Criteria
- The optional stage can be accepted or rejected independently of the core roadmap.
- If implemented, the catalog flow keeps explicit `--table` support intact.
- Catalog resolution failures are machine-readable and distinct from planning, compatibility, and runtime failures.
