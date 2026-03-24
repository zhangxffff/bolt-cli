# Daily Devx And Format Expansion

## Summary
Stage `05` turns the CLI in this repo from a functional MVP into a daily driver by expanding output formats and making the common developer loop faster, more predictable, and easier to automate.

This stage depends on `03` and `04`, because daily usage only works if the output contract is already stable.

## Scope Locked
- Expand supported output formats in a controlled way.
- Improve the day-to-day query and inspection experience for local development.
- Keep the UX aligned with the deterministic output shape from earlier stages.
- Keep full catalog support out of this stage; optional catalog work belongs to `07`.

## Step Breakdown
1.1 Identify which format expansions are most valuable for routine usage.
1.2 Keep output-mode selection explicit so scripts and humans can both rely on it.
1.3 Add examples and tests for each expanded format.
1.4 Backfill docs and usage notes after each format lands.

## Execution Status
| Field | Value |
| --- | --- |
| Status | not_started |
| Owner | cli-devx-format |
| Write Scope | `docs/roadmap/05-daily-devx-and-format-expansion.md`; future `cpp/cli/*`; future `cpp/tests/*` |
| Dependencies | `03`; `04` |
| Started At | TBD |
| Last Updated At | 2026-03-24 UTC |
| Completed At | TBD |
| Changed Files | none yet |
| Commands Run | none yet |
| Verification Result | not run |
| Review Result | pending |
| Next Action | define the first set of format expansions after `03` and `04` stabilize the contract |

## Exit Criteria
- The CLI supports the agreed format set for daily use.
- Examples and tests show the intended script and human workflows.
- The output contract remains compatible with the earlier stages.
