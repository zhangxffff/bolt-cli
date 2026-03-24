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
### Pattern: `spark:array:array_repeat.empty_or_null_literals`
- Status: `todo_optional_gap`
- First recorded: `2026-03-24`
- Corpus weight: `8` cases in the Round `006` array-repeat slice
- Representative files:
  - `spark/array/array_repeat.slt`
- Representative cases:
  - `SELECT array_repeat('123', 0);`
  - `SELECT array_repeat('123', -1);`
  - `SELECT array_repeat(NULL, 2);`
  - `SELECT array_repeat([NULL], 2);`
  - `SELECT array_repeat('123', CAST(NULL AS INT));`
- Stable failure category: `runtime_error`
- Stable diagnostic or reason: `Substrait conversion not supported for type case '31'`
- Why deferred:
  - Round `006` already unlocked the non-empty array-repeat cases by normalizing Velox array output.
  - The remaining failures collapse to one converter/runtime family rather than more parser or matcher work.
- What would unblock it:
  - Extend canonical `bolt` handling for the relevant Substrait literal/type shape used by empty and null-bearing array-repeat expressions.
