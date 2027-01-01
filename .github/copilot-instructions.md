# Copilot Cloud Agent Instructions for `bacnet-stack`

Read [CONTRIBUTING.md](../CONTRIBUTING.md) before you design a feature, fix a
bug, or change a pull request. That file is the contribution authority for
branch names, commit messages, pull request text, coding style, tests, and
CI. If another instruction conflicts with `CONTRIBUTING.md`, follow
`CONTRIBUTING.md`.

## What this repository is
- BACnet protocol stack in C with:
  - core library in `src/`
  - demo applications in `apps/`
  - unit/integration tests in `test/`
  - platform ports in `ports/`
- Two primary build systems are used in CI:
  - GNU Make (broad demo/port build matrix)
  - CMake (library/apps and tests)
- Makefile demo apps and the root CMake project do not use the same defaults
  for every option. CMake enables `BAC_ROUTING` by default. Most Makefile
  apps do not, except `gateway` and `gateway2`.

## High-value paths to check first
- `README.md` - project overview and standard local commands
- `CONTRIBUTING.md` - contribution workflow, CI expectations, and naming
- `doc/code-standard.txt` - portable C rules
- `Makefile` - top-level targets used by CI (`all`, `test`, `gateway`,
  `cppcheck`, `scan-build`, etc.)
- `test/Makefile`, `test/CMakeLists.txt`, and `test/README.md` - how tests
  are configured and run
- `.github/workflows/*.yml` - authoritative CI behavior and dependency setup
- Nearby source, tests, and build files for the module you will change

## Designing a feature or fixing a bug
1. Read the issue or defect, then read the current implementation and the
   tests that already cover it.
2. Match the surrounding module style. Keep the change narrow.
3. For protocol behavior, check ANSI/ASHRAE 135 and the existing handlers
   before you change a property, service, or encoding path.
4. Reuse existing helpers, APIs, and configuration macros. Search
   `src/bacnet/` and `src/bacnet/basic/sys/` first.
5. If a caller gains a new dependency, update every Makefile and
   CMakeLists.txt that compiles that caller. Then build the apps and unit
   tests that use those files. A test that already links the extra module
   can hide a missing link in `gateway`, `server-basic`, or the Device test.
6. Preserve existing return values and synchronous behavior unless the task
   is to change them. Check nested and re-entrant paths, shared static
   buffers, `BAC_ROUTING`, and optional compile flags.
7. Add or update a regression test when a unit test can express the defect
   or the new behavior.

## Addressing a pull request
1. Fetch the current review threads and the CI results for the pull request
   head commit.
2. Treat each comment as a claim. Confirm it in the source, the tests, and
   the BACnet standard when the comment is about protocol behavior.
3. Change the code only for a real defect that fits this library. Reply with
   evidence when the claim is not a defect.
4. Keep review fixes inside the pull request scope.
5. After the fixes, rerun pre-commit, rebuild the affected apps and tests,
   and inspect CI again. A passing subset of unit tests is incomplete until
   the linking apps and CI jobs also pass.
6. Use the pull request title and description form in `CONTRIBUTING.md`.
   The merge commit uses that title and description.

## Recommended execution strategy
1. **Keep changes narrow**: this codebase has large build matrices; avoid
   unrelated edits, extra folders, and generated build output.
2. **Start with the quickest relevant checks** for touched areas, then
   expand to every app and test that compiles the changed files.
3. **Mirror CI commands** whenever possible (prefer existing Make targets).
4. **For docs-only changes**, run formatting and lint checks that apply to
   Markdown and YAML. Run a full cross-platform build when the documentation
   change also edits build files.
5. **Do not commit** local CMake directories, binaries, coverage output, or
   other generated files.

## Common commands
### Build
- Main demo/library build (used broadly):
  - `make clean all`
- Gateway build, which compiles shared sources with `-DBAC_ROUTING`:
  - `make clean gateway`
- CMake build (alternative path, also used in workflow):
  - `cmake -S . -B build -DCMAKE_BUILD_TYPE=RelWithDebInfo`
  - `cmake --build build`
- CMake build from root folder for ALL tests:
  - `mkdir -p test/build && cmake -S ./test -B test/build`
  - `cmake --build test/build`

Run `make clean` before you switch between `make gateway` and `make apps`.
The gateway objects keep `BAC_ROUTING`, and a later `make apps` link can
fail with undefined `Routed_Device_*` symbols.

### Test
- Standard top-level test target:
  - `make test`
- If already configured under `test/build`:
  - `cd test/build && ctest --quiet --output-on-failure`
- For single module test build and run from the root folder (e.g.,
  `bacstr.c` => `test_bacstr` or `_bacstr`):
  - `mkdir -p test/build && cmake -S ./test -B test/build`
  - `ctest --test-dir test/build --output-on-failure -R '_bacstr$'`
- Demo-app checks, when the change affects apps, handlers, encoding, or
  server objects:
  - `make integration`
  - `make compliance`

When you change object or service code, also build the unit tests that
compile those files. The Device test and `server-basic` are common link
checks for object modules.

### Lint/format/static checks
- Pre-commit hooks (format + quality gates used by CI):
  - `pre-commit run --all-files`
- Pre-commit hooks for only the files changed in the current branch:
  - `pre-commit run --from-ref origin/master --to-ref HEAD`
- Additional Make targets used in CI:
  - `make scan-build`
  - `make cppcheck`
  - `make splint`
  - `make spell`

## Dependency notes (from workflows)
- Frequent Linux package requirements:
  - `libconfig-dev` (router/gateway/app builds)
  - `lcov` (coverage step in test flow)
  - `clang-tools`, `cppcheck`, `splint`, `flawfinder`, `codespell` (quality jobs)
- BACnet/SC related builds/tests additionally require `libwebsockets`,
  `libssl`, `libuv`, `libcap` (see `bsc-tests-*` and `gcc.yml`).

## Runtime/network configuration hints
Demo apps rely on environment variables (see `doc/README.utils`), especially:
- `BACNET_IFACE`
- `BACNET_IP_PORT`
- `BACNET_BBMD_PORT`
- `BACNET_BBMD_TIMETOLIVE`
- `BACNET_BBMD_ADDRESS`

## Known issues encountered during onboarding and workarounds
1. **`pre-commit` not installed by default**
   - Error: `pre-commit: command not found`
   - Workaround used:
     - `python3 -m pip install --user pre-commit`
     - `~/.local/bin/pre-commit run --all-files`

2. **`make test` can fail after successful test build/run when `lcov` is missing**
   - Error at the end of `make test`: `lcov: No such file or directory`
   - Why: `test/Makefile` always runs the `lcov` target after `ctest`
   - Workarounds:
     - Install lcov (`sudo apt-get install -y lcov`) and rerun `make test`, or
     - Run tests directly without coverage generation:
       - `cd test/build && ctest --quiet --output-on-failure`

3. **`make clean` may print missing AVR toolchain messages on environments without AVR GCC**
   - Observed message: `/bin/sh: 1: avr-gcc: not found` from `ports/atmega328` clean path
   - Impact: host Linux app build still completed successfully in this environment
   - Workarounds:
     - Install AVR toolchain when working on AVR ports (`gcc-avr avr-libc binutils-avr`), or
     - Focus on host-only targets when AVR work is out of scope.

4. **A default app build can hide a compile or link error**
   - Object modules such as Channel are linked into `gateway`,
     `server-basic`, and several unit tests that do not link every client
     module.
   - Optional flags such as `BBMD6`, `BACNET_USE_DOUBLE=0`, a small
     `MAX_APDU`, and `-std=gnu89` need their own compile check when the
     change touches those paths.

## Code style and conventions
- Formatting is enforced by `.clang-format` and pre-commit hooks.
- `.editorconfig` enforces spaces (indent size 4 by default; YAML 2;
  Makefiles use tabs).
- Naming conventions and BACnet-specific type/function naming guidance are
  in `CONTRIBUTING.md`.
- Commit subjects use the `<area>: <summary>` form in `CONTRIBUTING.md`.
- Do not edit `CHANGELOG.md` in a feature or bug-fix pull request unless
  the maintainers request that update.
- Base pull requests on `master`. CI runs for a base branch name without a
  slash.

## When modifying CI or build logic
- Validate against the related workflow files in `.github/workflows/`.
- Treat CI/build/config changes as non-trivial and verify affected
  Make/CMake paths locally when feasible.
- Keep Makefile and CMake defaults in agreement when a demo server behavior
  depends on an option such as `BAC_ROUTING` or `INTRINSIC_REPORTING`.
