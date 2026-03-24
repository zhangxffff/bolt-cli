# Testcase Pattern TODO

## Purpose
This document records testcase patterns that are clearly out of scope for the active coverage-first loop.

A pattern belongs here when:
- repeated failures collapse to one stable unsupported reason
- the pattern depends on setup not currently owned by the thin `bolt_sqllogictest` wrapper
- rewrite/lowering still leaves a canonical `bolt` gap that should be handled later

Patterns should be recorded here quickly instead of blocking additional coverage growth.

## Entry Template
### Pattern: `<pattern-id>`
- Status: `todo_optional_gap`
- First recorded:
- Corpus weight:
- Representative files:
- Representative cases:
- Stable failure category:
- Stable diagnostic or reason:
- Why deferred:
- What would unblock it:

## Current Entries
- None yet. The first entries should be added as soon as the coverage-first loop encounters stable unsupported patterns.
