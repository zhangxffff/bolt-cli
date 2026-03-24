# Substrait Compatibility Layer Plan

## Summary
This document defines the shared Substrait compatibility layer for the new `bolt-cli` repo. It is not a separate roadmap stage. It starts in Stage `02` and is then reused by ClickBench (`03`) and sqllogictest (`04`).

The key repo-split decision is that the compatibility layer lives here, not inside `bolt`. `bolt` keeps the real converter and execution engine; this repo adds validation, diagnostics, and classification on top of the public `bolt` API.

## Goals
- Define one repo-local source of truth for "supported", "unsupported", and "failed later in conversion/runtime".
- Reuse `bolt` public Substrait headers instead of forking the converter.
- Produce stable diagnostics for CLI JSON, ClickBench ledgers, and sqllogictest known-failures.
- Keep `bolt` changes minimal and focused on package/export issues.

## Non-Goals
- Replacing `bolt/substrait` conversion.
- Building a new planner.
- Folding catalog resolution into compatibility.
- Turning this into a giant framework before Stage `02` starts.

## Repo Placement
Planned home in this repo:
- `cpp/substrait_compat/CapabilityRegistry.h`
- `cpp/substrait_compat/CapabilityRegistry.cpp`
- `cpp/substrait_compat/Diagnostics.h`
- `cpp/substrait_compat/Diagnostics.cpp`
- `cpp/substrait_compat/Validator.h`
- `cpp/substrait_compat/Validator.cpp`
- `cpp/substrait_compat/ConversionContext.h`
- `cpp/substrait_compat/ConversionContext.cpp`
- `cpp/tests/CompatibilityValidatorTest.cpp`

Integration points:
- `cpp/cli/*`
- `cpp/runtime/*`
- public `bolt` headers from the Conan package

The cross-repo boundary for this design is tracked in [Bolt Dependency Boundary](./bolt-dependency-boundary.md).

## Current State
- `bolt` already owns:
  - `bolt/substrait/SubstraitToBoltPlan.h`
  - `bolt/substrait/SubstraitToBoltExpr.h`
  - `bolt/substrait/BoltSubstraitSignature.h`
  - `bolt/substrait/SubstraitExtensionCollector.h`
- This repo now has the first shared validator slice in `cpp/substrait_compat/*`.
- Stage `02` already uses that validator to fail unsupported plans before runtime execution.
- Aggregate is intentionally classified as `compatibility_gap` in the current MVP boundary; enabling it later is an explicit follow-up, not a silent runtime behavior change.

## Planned Abstractions
### CapabilityRegistry
Owns declared support metadata for:
- relations
- expressions
- types
- functions
- extensions

### CompatibilityDiagnostic
Machine-readable record with:
- code
- category
- severity
- summary
- detail
- plan path
- function or type name when available

Primary categories:
- `frontend_gap`
- `compatibility_gap`
- `converter_gap`
- `runtime_gap`

### CompatibilityValidator
Walks a Substrait plan before conversion and reports unsupported structure with stable diagnostics.

### ConversionContext
Holds plan-scoped metadata needed by the validator and later runtime conversion:
- extension declarations
- function anchors
- feature flags
- capability registry reference

## Staged Use
### Stage `02`
- Build the minimum compatibility model in this repo.
- Validate the helper-produced plan before calling into `bolt`.
- Surface diagnostics in CLI JSON output.

### Stage `03`
- Reuse diagnostic codes to classify ClickBench failures.

### Stage `04`
- Reuse diagnostic codes for sqllogictest known-failures and CI artifacts.

## Bolt-Side Expectations
`bolt` does not need a new compatibility module for the minimal split. It does need to expose enough public surface for this repo to consume:
- public Substrait converter headers
- any generated headers they require
- stable imported target metadata through `bolt::bolt_engine`

If any of these are missing, fix them in `bolt` packaging instead of moving this layer back into `bolt`.

## Verification Plan
Stage `02` should record:
- standalone build command for this repo
- compatibility unit tests
- CLI commands that exercise unsupported relation, function, and type cases

Stage `03` should record:
- benchmark harness command
- per-query status export

Stage `04` should record:
- sqllogictest smoke command
- machine-readable failure report export

## Open Questions
- How much capability metadata should be derived from `BoltSubstraitSignature` versus explicitly declared here?
- Whether partial support should be modeled as warnings or hard failures in Stage `02`.
- Whether extension validation should split URI, anchor, and payload-shape checks.
