# Substrait Compatibility Layer Plan

## Summary
This document defines the shared Substrait compatibility layer for the new `bolt-cli` repo. It is not a separate roadmap stage. It starts in Stage `02` and is then reused by ClickBench (`03`) and sqllogictest (`04`).

The key repo-split decision is that the compatibility layer lives here, not inside `bolt`. `bolt` keeps the real converter and execution engine; this repo adds validation, diagnostics, and classification on top of the public `bolt` API.

The next repo-split decision is that DataFusion-specific lowering also lives here. `bolt-cli` owns `DataFusion Substrait -> Bolt-compatible Substrait`; `bolt` owns `Bolt-compatible Substrait -> Bolt Plan -> execution`.

## Goals
- Define one repo-local source of truth for "supported", "unsupported", and "failed later in conversion/runtime".
- Own the DataFusion-specific rewrite and lowering layer that normalizes helper-produced Substrait into the canonical shape expected by `bolt`.
- Reuse `bolt` public Substrait headers instead of forking the converter.
- Produce stable diagnostics for CLI JSON, ClickBench ledgers, and sqllogictest known-failures.
- Keep `bolt` changes minimal and focused on package/export issues.

## Non-Goals
- Replacing `bolt/substrait` conversion.
- Building a new planner.
- Teaching `bolt` about DataFusion-specific plan shapes when the mismatch can be normalized locally in this repo.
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
- `cpp/substrait_rewrite/PlanRewriter.h`
- `cpp/substrait_rewrite/PlanRewriter.cpp`
- `cpp/substrait_rewrite/FunctionMapping.h`
- `cpp/substrait_rewrite/FunctionMapping.cpp`
- `cpp/substrait_rewrite/AggregateLowering.h`
- `cpp/substrait_rewrite/AggregateLowering.cpp`
- `cpp/tests/CompatibilityValidatorTest.cpp`
- `cpp/tests/SubstraitPlanRewriterTest.cpp`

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
- The current mainline still treats aggregate as a gated `compatibility_gap`, but the planned route to enable it is first a repo-local rewrite/lowering pass in `bolt-cli`, not an immediate `bolt` change.

## Ownership Boundary
### `bolt-cli` owns
- DataFusion helper output shape normalization.
- Function alias rewriting when the semantic mapping is DataFusion-specific.
- Aggregate lowering from DataFusion-shaped Substrait into a Bolt-compatible canonical subset.
- Validation, diagnostics, and classification for pre-conversion failures.
- Recording post-rewrite canonical gaps as TODOs for optional follow-up support.

### `bolt` owns
- Canonical Bolt Substrait conversion.
- Bolt execution semantics.
- Canonical function/type support for the Substrait surface it claims to accept.

## Rewrite-First Policy
- If the helper emits a DataFusion-specific Substrait shape that can be normalized without changing user-visible SQL semantics, fix it in `bolt-cli`.
- If the rewritten plan becomes Bolt-compatible and executes, keep that support in the mainline `bolt-cli` path.
- If the rewritten plan is still rejected by `bolt`, do not keep widening the mainline contract blindly. Record the gap as an optional-support TODO and keep the current stable diagnostic in place until that follow-up is implemented.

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

### PlanRewriter
Owns DataFusion-specific normalization and lowering before validation and runtime conversion. The intended scope is:
- function alias rewriting
- aggregate measure lowering
- relation-shape normalization
- field and literal shape cleanup when the helper output is not already Bolt-compatible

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

## Optional Support Queue
If rewrite/lowering still leaves canonical gaps in `bolt`, track them here and in stage-specific roadmaps as optional follow-up support instead of treating them as hidden blockers.

Current optional-support candidates after rewrite probes:

| Area | Candidate Gap | Why It Stays Optional |
| --- | --- | --- |
| Aggregate lowering | Aggregate forms beyond the first allowlist, such as `DISTINCT`, masks, filters, or grouping-set variants | Mainline enablement should start from a narrow aggregate subset and keep wider semantics behind explicit follow-up tasks |
| Canonical aggregate support | Rewritten aggregate plans that still fail inside `bolt` conversion or execution | At that point the gap is no longer DataFusion-specific; it becomes a canonical `bolt` support item |
| Read-filter functions | `equal`, `not_equal`, and `like` if a canonical post-rewrite plan still fails in `bolt` | Current ClickBench evidence shows these are runtime-side gaps, not harness issues |
| Function aliases | DataFusion function spellings that do not have a clean 1:1 Bolt-compatible target after rewrite | These should be probed explicitly, then queued as optional follow-up instead of widening the main contract prematurely |

## Implementation Workstreams
The rewrite/lowering layer should land as a sequence of small, reviewable slices. The mainline target is not "support everything"; it is to establish a stable rewrite pipeline and then grow a narrow allowlist.

### Workstream 1: Rewrite Pipeline Scaffolding
Goal:
- create a dedicated rewrite pass between helper output and validator/runtime
- keep the current Stage `02` behavior unchanged when no rewrite rule matches

Files:
- create `cpp/substrait_rewrite/PlanRewriter.h`
- create `cpp/substrait_rewrite/PlanRewriter.cpp`
- create `cpp/tests/SubstraitPlanRewriterTest.cpp`
- modify `cpp/cli/CliRunner.cpp`
- modify `cpp/runtime/BoltRuntime.cpp` only if the rewriter needs a shared helper that is runtime-owned today

Expected behavior:
- decode helper plan
- apply zero or more rewrite rules
- validate the rewritten plan
- continue to runtime execution exactly as before

Verification:
- `cmake --build _build/Release/_build/Release --target bolt_cli_test -- -j20`
- `ctest --test-dir _build/Release/_build/Release -R 'bolt_cli(_compat|_runtime)?_test' --output-on-failure`

### Workstream 2: Function Mapping
Goal:
- move DataFusion-specific function alias handling into a repo-local mapping table
- keep canonical Bolt function semantics out of this layer

Files:
- create `cpp/substrait_rewrite/FunctionMapping.h`
- create `cpp/substrait_rewrite/FunctionMapping.cpp`
- modify `cpp/substrait_rewrite/PlanRewriter.cpp`
- extend `cpp/tests/SubstraitPlanRewriterTest.cpp`

Expected behavior:
- match DataFusion-specific function names or extension anchors
- rewrite only when there is a clear 1:1 Bolt-compatible target
- emit diagnostics when no safe rewrite target exists

Verification:
- focused unit tests for alias hits and misses
- no change to current Stage `02` smoke output for non-rewritten plans

### Workstream 3: Aggregate Lowering
Goal:
- enable a first aggregate allowlist in `bolt-cli`
- start from the smallest stable subset and leave the rest optional

Files:
- create `cpp/substrait_rewrite/AggregateLowering.h`
- create `cpp/substrait_rewrite/AggregateLowering.cpp`
- modify `cpp/substrait_compat/Validator.cpp`
- extend `cpp/tests/SubstraitPlanRewriterTest.cpp`
- extend `cpp/tests/CompatibilityValidatorTest.cpp`

Initial allowlist:
- `COUNT(*)`
- `COUNT(column)`
- `SUM`
- `MIN`
- `MAX`
- simple `GROUP BY`

Deferred to optional support until proven otherwise:
- `DISTINCT`
- aggregate filters
- aggregate masks
- grouping sets
- complex phase/state shapes

Verification:
- a rewritten aggregate plan should move from `unsupported_rel.aggregate` to either:
  - successful execution, or
  - a stable optional-support diagnostic that points at canonical `bolt` gap

### Workstream 4: Diagnostics And Optional TODO Capture
Goal:
- distinguish rewrite failures from canonical post-rewrite `bolt` gaps
- make post-rewrite unsupported cases visible in docs and ledgers

Files:
- modify `cpp/substrait_compat/Diagnostics.h`
- modify `cpp/substrait_compat/Diagnostics.cpp`
- modify `cpp/cli/CliRunner.cpp`
- modify `benchmarks/clickbench/clickbench.py`
- modify `docs/roadmap/03-clickbench-and-compatibility.md`
- modify `docs/roadmap/current-context.md`

Expected behavior:
- rewrite-stage failures stay in `compatibility_gap` with rewrite-specific codes
- canonical post-rewrite `bolt` failures are recorded into the optional-support queue
- ClickBench ledger keeps those cases reviewable instead of silently reclassifying them

Verification:
- CLI JSON carries stable diagnostic codes
- ClickBench summary can enumerate post-rewrite optional gaps by query id

## Detailed Task List
### Task 1: Land the Rewrite Hook
- [ ] Add `PlanRewriter` interface and no-op implementation.
- [ ] Add unit tests proving the no-op path preserves the current plan bytes for non-matching cases.
- [ ] Call the rewriter from `CliRunner` before the validator.
- [ ] Re-run Stage `02` smoke tests to prove no regression.

### Task 2: Land Function Alias Mapping
- [ ] Add a mapping table for DataFusion-specific aliases and extension anchors.
- [ ] Write tests for supported aliases, unsupported aliases, and anchor mismatches.
- [ ] Keep unsupported aliases as stable diagnostics instead of implicit fallthrough.
- [ ] Re-run the ClickBench seed harness to confirm bucket stability.

### Task 3: Land Aggregate Lowering Skeleton
- [ ] Add a dedicated aggregate-lowering pass that can inspect and rewrite `AggregateRel`.
- [ ] Write tests for the first allowlist and for deferred shapes.
- [ ] Keep deferred aggregate shapes behind explicit optional-support diagnostics.
- [ ] Update the validator so aggregate is no longer blocked unconditionally once a rewritten allowlisted shape is present.

### Task 4: Probe Canonical Post-Rewrite Support
- [ ] Route rewritten aggregate candidates into the existing runtime path.
- [ ] Record which allowlisted aggregates now execute successfully.
- [ ] For rewritten plans that still fail in canonical `bolt`, capture the exact diagnostic and add it to the optional-support queue in docs.
- [ ] Do not widen the default allowlist until the rewritten subset is stable.

### Task 5: Push Results Into ClickBench And sqllogictest
- [ ] Extend ClickBench summaries to separate pre-rewrite gaps from post-rewrite optional gaps.
- [ ] Add sqllogictest fixtures that lock the current rewrite-success and rewrite-still-unsupported behavior.
- [ ] Update roadmap docs with the new baseline after the first rewrite slice lands.

## Parallel Ownership
These workstreams are intended to run in parallel with disjoint write scopes.

### Subagent A: Rewrite Pipeline
Owns:
- `cpp/substrait_rewrite/PlanRewriter.*`
- `cpp/tests/SubstraitPlanRewriterTest.cpp`
- `cpp/cli/CliRunner.cpp`

Goal:
- land the no-op rewrite hook and its test harness

### Subagent B: Function Mapping And Aggregate Lowering
Owns:
- `cpp/substrait_rewrite/FunctionMapping.*`
- `cpp/substrait_rewrite/AggregateLowering.*`
- `cpp/substrait_compat/Validator.cpp`
- `cpp/tests/CompatibilityValidatorTest.cpp`

Goal:
- land the first mapping/aggregate allowlist and keep deferred shapes behind explicit diagnostics

### Subagent C: Ledger And Report Integration
Owns:
- `benchmarks/clickbench/clickbench.py`
- `rust/bolt_sqllogictest/fixtures/*`
- `rust/bolt_sqllogictest/tests/*`
- `docs/roadmap/03-clickbench-and-compatibility.md`
- `docs/roadmap/current-context.md`

Goal:
- reflect rewrite outcomes in ClickBench and sqllogictest outputs
- record optional-support TODOs when canonical `bolt` still rejects rewritten plans

### Main Thread
Owns:
- overall review
- integration of returned slices
- final verification
- updates to this document

The main thread should not implement the worker-owned code while those workers are active.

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
