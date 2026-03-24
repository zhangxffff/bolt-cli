# Bolt Dependency Boundary

## Summary
This document defines the minimal cross-repo contract between `bolt-cli` and `bolt`.

The split is intentionally narrow:
- `bolt` provides engine code and a Conan package.
- `bolt-cli` provides the CLI binary, Rust/DataFusion helper, compatibility reporting, ClickBench, sqllogictest, and optional catalog work.

## Bolt Must Provide
Through Conan, `bolt` must expose:
- imported target `bolt::bolt_engine`
- public headers needed by the CLI/runtime path, including:
  - `bolt/common/base/*`
  - `bolt/substrait/*`
  - any public `bolt/core/*`, `bolt/exec/*`, `bolt/connectors/*` headers required by the runtime
- generated headers and compile definitions required by those public headers
- correct link dependencies and link flags on the imported target

## Bolt Should Not Own
After the split, `bolt` should not own:
- the `bolt-cli` binary
- the Rust/DataFusion helper
- ClickBench harness code
- sqllogictest runner code
- optional catalog UX and CLI flags

## High-Probability Required Changes In Bolt
These are the changes most likely to be required once the first external consumer build runs:
- fix missing exported headers in the Conan package
- fix missing generated headers used by public Substrait headers
- fix imported-target properties or transitive link dependencies on `bolt::bolt_engine`
- add an external-consumer smoke test in the `bolt` repo so future packaging regressions are caught early

## Changes Already Proven Necessary
The standalone `bolt-cli` verification has already required these `bolt`-side fixes:
- `bolt/conanfile.py`
  - editable-mode Conan consumption now maps `bolt::bolt_engine` include dirs to `.` and lib dirs to `_build/<BuildType>/bolt`
  - without this, `find_package(bolt)` resolved the target name but still searched for `libbolt_engine.a` under `/home/.../bolt/lib`
- `bolt/type/HugeInt.h`
  - external consumers needed a public `std::hash<int128_t>` / `std::hash<uint128_t>` definition so `bolt` headers using `folly::F14*` containers remain self-contained outside the monorepo
- `bolt/type/DecimalUtil.h`
  - external consumers needed the decimal-to-string helper to stop relying on a `std::to_chars(uint128_t)` overload that is not available in this toolchain

This is exactly the kind of minimal packaging repair the split expects in `bolt`: no CLI logic moved back, only external-consumer correctness.

One narrow gap is still open:
- `parse::registerTypeResolver()` is not linked into `bolt::bolt_engine`
  - the current `bolt-cli` runtime path works around this by not depending on that symbol
  - if future external consumers truly need it, `bolt` will need either a wider component boundary or a runtime-oriented public entrypoint

Current Stage `02` close-out does not require additional `bolt` widening beyond that. The narrowed Parquet-only MVP keeps ORC and broader parser/runtime exposure out of the blocking set.

## Changes That Are Not Required For The Minimal Split
These are explicitly out of scope for the first migration:
- creating a dedicated `bolt_cli_runtime` library in `bolt`
- moving ClickBench or sqllogictest back into `bolt`
- adding catalog support to `bolt`
- adding a new `bolt/substrait/compat` module in `bolt`

## Bolt-CLI Ownership
This repo owns:
- `cpp/cli/*`
- `cpp/tests/*`
- `rust/bolt_datafusion_frontend/*`
- future `cpp/runtime/*`
- future `cpp/substrait_compat/*`
- future ClickBench and sqllogictest harnesses
- all roadmap and interface docs

## Verification Checklist
- add `bolt` as a Conan editable or consume a packaged reference
- configure this repo against `bolt/main@local/dev`
- compile a target that includes `bolt/common/base/Exceptions.h`
- compile a target that includes `bolt/substrait/SubstraitToBoltPlan.h`
- link that target against `bolt::bolt_engine`
- record any missing export or packaging gap back into `bolt`
