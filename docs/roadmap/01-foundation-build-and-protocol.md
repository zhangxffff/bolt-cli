# Foundation Build And Protocol

## Summary
Stage `01` in the old `bolt` monorepo is already complete and serves as the historical source for the current stub CLI. In this repo, Stage `01` means rehosting that foundation so it builds independently against `bolt` through Conan.

The command contract remains the same as the monorepo foundation:
- one SQL positional argument
- `--format table|json`
- `--dump_substrait`
- `--datafusion_frontend_binary`

The standalone argument contract is tracked in [Bolt CLI Argument Interface](./bolt-cli-argument-interface.md).

## Scope Locked
- Keep the current stub behavior intact while moving ownership into this repo.
- Build the C++ CLI from `cpp/cli` and the Rust helper from `rust/bolt_datafusion_frontend`.
- Depend on `bolt` through Conan instead of source-tree includes or in-repo CMake wiring.
- Keep tests local to this repo and free of `bolt_testutils`.
- Do not start the real query path in this stage.

## Repo Boundary
- This repo owns the executable, helper, help text, output stub, and CLI tests.
- `bolt` only supplies public engine headers, libraries, and Conan package metadata.
- Any missing exported headers, generated headers, or target properties are tracked in [Bolt Dependency Boundary](./bolt-dependency-boundary.md).

## Step Breakdown
1.1 Copy the stable stub sources from `bolt` and drop in-repo `bolt/tool/cli` path assumptions.
1.2 Add standalone root build files: `CMakeLists.txt`, `conanfile.py`, `.gitignore`, and `cpp/CMakeLists.txt`.
1.3 Keep the helper path rules and install-layout assumptions explicit for the new repo.
1.4 Verify the repo can build the stub CLI and helper against `bolt/main@local/dev`.
1.5 Record any packaging gaps that must be fixed in `bolt` before Stage `02`.

## Execution Status
| Step | Status | Owner | Notes | Next Action |
| --- | --- | --- | --- | --- |
| 1.1 | done | cli-foundation | Stable stub sources copied into `cpp/cli`, `cpp/tests`, and `rust/bolt_datafusion_frontend`; experimental Stage `02` drift from the source repo was not carried over. | keep the stub stable until `02` starts |
| 1.2 | done | cli-foundation | Added standalone `CMakeLists.txt`, `conanfile.py`, local `cpp` build files, and `.gitignore`. | run Conan install + CMake configure |
| 1.3 | done | cli-foundation | Local include paths now point at `cpp/cli`; installed helper fallback now targets `libexec/bolt-cli/bolt_datafusion_frontend`. | verify the new layout in smoke tests |
| 1.4 | done | cli-foundation | Verified the standalone repo against a Conan-editable `bolt`: install, configure, build, test, and stub smoke all pass. | start `02` |
| 1.5 | done | roadmap-docs | The first external-consumer gap in `bolt` was identified and fixed: editable Conan consumption now maps `bolt_engine` to `_build/<BuildType>/bolt`. | keep further `bolt` packaging gaps tracked in the dependency-boundary doc |

## Evidence And Verification
- Historical foundation source:
  - `bolt/tool/cli/CliRunner.h`
  - `bolt/tool/cli/CliRunner.cpp`
  - `bolt/tool/cli/Main.cpp`
  - `bolt/tool/cli/tests/CliRunnerTest.cpp`
  - `rust/bolt_datafusion_frontend/src/main.rs`
- Rehosted build files now live in:
  - `CMakeLists.txt`
  - `conanfile.py`
  - `cpp/CMakeLists.txt`
  - `cpp/tests/CMakeLists.txt`
- The Rust helper declares `datafusion` as an optional Stage `02` dependency so the repo boundary is explicit before the planner work starts.
- Standalone verification commands:
  - `PATH="$HOME/.venv/bin:$PATH" conan editable add /home/zhangxffff/Workspace/bolt --name=bolt --version=main --user=local --channel=dev`
  - `PATH="$HOME/.venv/bin:$PATH" conan install . -of _build/Release -s build_type=Release --build=missing`
  - `cmake --preset conan-release`
  - `cmake --build _build/Release/_build/Release --target bolt_cli -- -j2`
  - `cmake --build _build/Release/_build/Release --target bolt_cli_test -- -j2`
  - `cargo check --manifest-path rust/Cargo.toml -p bolt_datafusion_frontend`
  - `ctest --test-dir _build/Release/_build/Release -R bolt_cli_test --output-on-failure`
  - `_build/Release/_build/Release/cpp/bolt-cli --format json 'SELECT 1'`
  - `_build/Release/_build/Release/cpp/bolt-cli 'SELECT 1' --dump_substrait`
- Verified results:
  - `bolt-cli` builds and runs from this repo.
  - the Rust helper builds both through `cargo check` and through the CMake custom target.
  - CLI unit tests pass.
  - JSON and table-mode stub output match the Stage `01` contract.
- Required `bolt`-side change already applied during verification:
  - `bolt/conanfile.py` now exposes editable-mode include and lib directories for `bolt::bolt_engine`.

## Decision Log
- Keep the stub behavior minimal until the repo verifies its standalone dependency chain.
- Prefer Conan-editable consumption of `bolt` during migration instead of copying engine code or using ad hoc include paths.
- Keep the initial test suite narrow and self-contained.
- Preserve the Stage `01` command shape so `02` can extend it rather than replace it.

## Blockers
- No active Stage `01` blockers remain.
- Historical note: the first standalone build exposed an editable Conan packaging gap in `bolt`; that gap is now fixed in `bolt/conanfile.py`.

## Exit Criteria
- `bolt-cli` builds in this repo through Conan + CMake.
- The Rust helper builds from this repo through Cargo.
- The stub binary runs and prints the same Stage `01` output semantics as before.
- Any required `bolt` packaging fixes are captured before Stage `02` starts.
