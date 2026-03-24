# Agent And Automation

## Summary
Stage `06` extends this repo for agent-facing and automation-heavy workflows, using the stable query path, formats, and verification story from the earlier stages.

This stage is the last step in the core roadmap because it depends on the CLI being reliable enough for autonomous use.

## Scope Locked
- Define agent-friendly invocation and automation hooks.
- Support structured outputs and repeatable command behavior for tools and subagents.
- Keep the focus on automation, not on introducing a new query engine surface.

## Step Breakdown
1.1 Identify the automation paths that matter most for agents, scripts, and local tooling.
1.2 Shape CLI output and error semantics so a calling process can trust them.
1.3 Add lightweight automation hooks or protocol adapters.
1.4 Document supported automation patterns so downstream tooling can use them without guesswork.

## Execution Status
| Field | Value |
| --- | --- |
| Status | not_started |
| Owner | cli-agent-automation |
| Write Scope | `docs/roadmap/06-agent-and-automation.md`; future automation adapters and reports |
| Dependencies | `05` |
| Started At | TBD |
| Last Updated At | 2026-03-24 UTC |
| Completed At | TBD |
| Changed Files | none yet |
| Commands Run | none yet |
| Verification Result | not run |
| Review Result | pending |
| Next Action | define the first agent-facing automation contract after `05` lands |

## Exit Criteria
- The CLI has a clear automation contract suitable for tools and agents.
- Usage examples are documented and verified against final output behavior.
- The roadmap can be handed off as a stable end state for downstream consumers.
