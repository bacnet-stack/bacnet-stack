# Contributing to BACnet Stack

Thank you for your interest in contributing to the BACnet stack.
Please review the following guidelines for contributing new code
or documentation to the project.

Read [README.md](README.md) for the project overview and the usual local
commands. Read [test/README.md](test/README.md) before you add or change
tests. Read [doc/code-standard.txt](doc/code-standard.txt) for the portable
C rules that this library follows.

## GitLab Workflow and Versioning

The CMakeLists.txt, CHANGELOG.md, and version.h contain the version number.

This project aspires to adhere to [Semantic Versioning](https://semver.org/spec/v2.0.0.html).

We utilize a GitLab-style workflow for managing changes and releases.
When developing features or preparing release candidates, please reflect
the release candidate stages using `-rc1`, `-rc2`, etc., in the
`src/bacnet/version.h` file.

Specifically, update the `BACNET_VERSION_TEXT` string in the version.h file
to include the `-rc` suffix during the release candidate phase. For example:
```c
#define BACNET_VERSION_TEXT "1.6.0-rc1"
```
Once the release is confirmed and finalized, the suffix should be removed for
the official release version and a new branch created to track any bug fixes
for that release.

### CHANGELOG Updates

The CHANGELOG.md is typically updated by the maintainers outside of bugfix
or feature pull requests. Keeping CHANGELOG.md changes out of those pull
requests avoids merge conflicts and makes it easier to backport fixes to
release branches. Contributors do not need to edit CHANGELOG.md in their
pull requests.

## Contribution Workflow

1. Start from an up-to-date `master` branch unless the maintainers name a
   different base. Inspect the staged and unstaged changes with `git status`
   and `git diff`.
2. Read the nearby modules, tests, and build files that already solve a
   similar problem. Keep the change limited to the files that the feature,
   bug fix, or review requires.
3. Check the changes against the code, platform, and naming guidance in this
   document. Fix any violations before you commit the change.
4. Do not edit CHANGELOG.md with a feature or bug fix unless the maintainers
   request the update.
5. Run `pre-commit run --files <changed files>`. Keep the changes consistent
   with `.clang-format`. Review and stage any formatting changes, then run the
   hooks again until they pass.
6. Build the project and run the tests that cover the change. Add or update
   tests under `test/` when practical. Build every app and unit test that
   compiles the changed source files.
7. Use a topic branch. If the current branch is `master` or another shared
   branch, create a branch with `git switch -c <name>`. Use the branch naming
   rules below.
8. Stage only the files that belong to the change. Do not stage unrelated
   files, local build directories, binaries, or other generated output.
9. Commit the staged files with a subject, body, and sign-off that follow the
   commit message rules below.

When a hook, build, or test fails, fix the failure within the scope of the
change. Do not commit the change if the failure remains unresolved.

After you open or update a pull request, inspect the CI results from the
Makefile matrix, the CMake builds, and the unit tests.

## Designing and Changing Code

Match the style, data structures, and control flow of the surrounding
modules. Keep the change small and consistent with the existing design.

When the change affects protocol behavior, object properties, services, or
encoding, check the requirement in ANSI/ASHRAE 135 and in the existing
implementation. Keep optional features optional. Do not assume that a peer
device supports a property or service that the standard marks as optional.

Search `src/bacnet/` and `src/bacnet/basic/sys/` for an existing helper,
configuration macro, or API before you add a new one. Use the configuration
macros that the build already defines, such as `BACNET_ADDRESS_CACHE`,
`BAC_ROUTING`, `INTRINSIC_REPORTING`, and `BACNET_USE_DOUBLE`.

If you add a call from an object, service, or demo app to another module,
update every Makefile and CMakeLists.txt that compiles that caller. Then
build the apps and unit tests that use those files. A unit test that already
links the extra module can hide a missing link in `gateway`, `server-basic`,
or another object test.

When you change a platform helper, update every backend that implements the
same API, including the Linux, BSD, and Windows ports when those files
exist. Keep the same behavior in each backend.

Preserve the existing return values, error codes, and synchronous results
unless the change is meant to alter that behavior. Check nested and
re-entrant paths when a handler can call the same write, read, or queue
path again. Give each nested call its own buffer when a shared static
buffer would overwrite the active request.

Validate lengths, indexes, NULL pointers, and buffer sizes before you copy,
encode, or decode network data. Add a regression test for the defect or the
new behavior when a unit test can express it.

The root CMake project enables `BAC_ROUTING` by default. Most Makefile demo
apps do not, except `gateway` and `gateway2`. A standalone server that
compiles with `BAC_ROUTING` still has to service the local device when
`Get_Num_Managed_Devices()` returns 0. Keep Makefile and CMake defaults in
mind when you change routed handlers, intrinsic reporting, or demo-server
behavior.

Compile optional paths that CI or the Makefiles can disable, such as
`BBMD6`, `BACNET_USE_DOUBLE=0`, a small `MAX_APDU`, and `-std=gnu89`. A
default host build can hide a compile error in those configurations.

## Addressing Review Comments

Treat each review comment as a claim. Confirm the claim in the source, the
tests, and the BACnet standard when the comment is about protocol behavior.
Change the code when the claim is a real defect that fits this library.
Reply with the evidence when the claim is not a defect, or when the
suggested change would break the standard, the existing API, or the build.

Keep review fixes inside the pull request scope. After each round of fixes,
run the pre-commit hooks, rebuild the affected apps and tests, and inspect
CI again. Resolve a review thread after the code and the reply address that
comment.

## Branch Naming

Use the format `<type>/[ticket_number-]short-form-of-what-it-does`.

- Use lowercase, dash-delimited words after the prefix, for example
  `bugfix/1234-dlenv-range-check` or `feature/time-sync-utc-offset`.
- Include the issue or PR number only when it is known.
- Use the whole prefix word. Clarity is more important than short names.

| Prefix | Use for |
| --- | --- |
| `build/` | build tools or external dependencies |
| `chore/` | generic maintenance without a product functionality change |
| `pipeline/` | Continuous Integration (CI) configurations or scripts |
| `docs/` | documentation changes |
| `feature/` | new features for the end user, not build scripts |
| `bugfix/` | bug fixes for the end user, not build scripts |
| `hotfix/` | multiple urgent bug fixes |
| `perform/` | source code changes that improve performance |
| `refactor/` | product code refactoring without a fix or feature |
| `revert/` | changes that undo previous commits |
| `style/` | code formatting or code style without a functionality change |
| `test/` | new or changed tests |

Choose the prefix that describes the main purpose of the change.

## Commit Messages and Pull Requests

Every commit message has three parts: a subject line, a body, and a
sign-off.

```text
<area>: <summary>

<What the change does and why it is needed>

Signed-off-by: <Real Name> <real.email@example.com>
```

- Write the subject as `<area>: <summary>` in lowercase. The area is the
  path or subsystem that changes. Separate nested areas with colons and
  spaces, for example `apps: writeprop:`, `bacnet: basic:`, or `ports: linux:`.
  Keep the subject concise and use the imperative mood. Write subjects in
  this area form, such as `bacnet: basic: sys: days: reject out-of-range
  day-of-year values`.
- Write a required body that explains what the change does and why it is
  needed. Include the root cause, context, or architectural effect. Use the
  imperative present tense and ASD-STE100 Simplified Technical English.
- Write a sign-off with a real name and a real, active email address.
  Use a personal or project address. Maintainers reject a pseudonym or a
  GitHub `no-reply` address.
- Append a PR number as `(#<PR>)` to the subject only when the number is known.

The PR title and description must match this commit message template. The PR
title and description are used in the merge commit as the only commit
message, so the PR title is the subject line and the PR description is the
body and sign-off. Write the description as that body and sign-off.

For example, a driver bug fix can use:

```text
apps: writeprop: fix property write handling

Fix the handling of property writes to ensure that the correct values are
applied to the target properties. This prevents inconsistent target values.

Signed-off-by: Jane Doe <jane.doe@example.com>
```

A subsystem change can use:

```text
bacnet: basic: object: lo: add optional lighting output property

Add an optional property to the lighting output object to allow the object
to expose the required application value.

Signed-off-by: John Smith <john.smith@example.com>
```

## Pre-commit Hooks

This project uses `pre-commit` to ensure code formatting and quality standards.
Developers are expected to install and use it locally so that checks and
formatting happen automatically before every commit.

Setting up a Python virtual environment and configuring pre-commit involves
four primary steps: environment creation, tool installation, configuration,
and Git hook activation. For example:
```bash
python -m venv .venv
source .venv/bin/activate
pip install pre-commit
pre-commit install
pre-commit --version
```

This ensures that your code complies with our coding conventions and saves time
during code review. Keep changes consistent with `.clang-format`.

## CI Expectations (.github/workflows)

All code contributions are subjected to automated CI testing via GitHub Actions
defined in `.github/workflows/`.
The workflows include:
- Build verification across OS platforms (Linux, macOS, Windows, Raspberry Pi)
- Build variations across embedded microcontrollers (ESP32, STM32/AT91, xmega/AVR, etc.)
- Build for C standards: gnu89 (C89+extensions), gnu99, gnu11, gnu17
- Lint validation using scan-build, cppcheck, and flawfinder
- pre-commit using clang-format and other tools to enforce code style
- CodeQL static analysis

Contributions that break the build or introduce new warnings will not be
merged. Existing unit tests must continue to pass. Add tests under `test/` for
new functionality when practical. Follow the existing test layout and register
new test directories with CMake. See the [unit testing README](test/README.md)
for test conventions, framework details, and instructions for running tests.
The demo apps also have integration and compliance tests, described in
[Integration and Compliance Testing](#integration-and-compliance-testing).

Build both the Makefile apps and the CMake library or tests when a change
can affect either path. The two builds do not use the same defaults for
every option. After a change to shared object or service code, also build
`make gateway` and the unit tests that compile those object files, such as
the Device test.

Base each pull request on `master`. The CI workflows run for pull requests
that have a base branch name without a slash. A pull request with a base
branch such as `bugfix/example` does not start the CI jobs.

## Integration and Compliance Testing

The unit tests check the library modules. Two more kinds of tests in `test/`
check the built demo apps. `make test` does not run them, so run them locally
when your change affects the demo apps, the service handlers, the encoding and
decoding, or the objects that the demo servers use. Both recipes build the demo
apps first, and both can also run with CTest.

- Integration tests (`make integration`) run the demo client apps against the
  demo server apps on the loopback interface, to check that the apps work
  together end to end. They also run every demo app with `--version` and
  `--help`, so a new demo app needs both options and an entry in `ALL_APPS` in
  `test/integration/test_apps.py`. They use only the Python 3 standard library,
  need no root privileges, and send nothing on a real network. Add a test there
  when you add or change app behavior and it is practical. See the
  [integration testing README](test/integration/README.md).
- Compliance tests (`make compliance`) run
  [BACpicker](https://github.com/bacnet-stack/bacpicker), a tool for the
  ANSI/ASHRAE 135.1 conformance tests, against the `bacserv` demo server.
  `bacserv` does not pass every test yet, and the tests that are known to fail
  are in `test/compliance/known-failures.json`. A new failure is a regression
  and fails the run. A known failure that now passes also fails the run, so
  remove it from that file when you fix it. The first run installs BACpicker,
  which needs network access. See the
  [compliance testing README](test/compliance/README.md).

## Local Build Guidance

The `apps/Makefile` manages the shared library and the applications built under
`apps/`. The Makefile in the repository root provides most, but not all, build
targets and configures the project include paths for those targets. Use the
appropriate root-level target when one exists, such as `make mstp` for MS/TP
applications including `router-mstp`; otherwise use the corresponding target
from `apps/Makefile`. Invoking an application Makefile directly from a deeper
subdirectory is not self-contained and can fail before compilation with a
missing header such as `bacnet/bacdef.h`.

The `make gateway` and `make gateway2` targets build the shared source files
with `-DBAC_ROUTING` in the source folders. If you then run `make apps`, the
link step fails with undefined `Routed_Device_*` symbols. Run `make clean`
before you change between these targets.

Use an out-of-source directory for CMake, such as `build/` or `test/build/`.
Those directories stay out of the commit. Root directories whose names start
with `build-` are ignored by Git, and they still do not belong in a pull
request.

To run one unit test after the test tree is configured:

```bash
mkdir -p test/build && cmake -S ./test -B test/build
ctest --test-dir test/build --output-on-failure -R '_bacstr$'
```

`make test` builds and runs the unit tests, then generates coverage. If
`lcov` is not installed, run the tests with CTest after the build succeeds.

## Code and Platform Guidelines

Keep code compatible with the supported C standards listed above; do not
introduce language features that break older supported standards unless
required. Declare local variables at the start of a function or block, before
executable statements, to follow the project's C89 style. Initialize variables
when a meaningful default is available, and ensure every variable is assigned
before it is read; do not rely on implicit initialization. Use explicit
parentheses around each independent comparison in compound `if` conditions,
even when operator precedence makes them optional. Prefer `if`/`else` blocks
over ternary operators when they make the control flow clearer and easier to
read. Use `/* */` comments in C source and header files. Preserve existing
SPDX license identifiers in source and header files. Header files under
`src/bacnet/` typically use `MIT`; most C source files use
`GPL-2.0-or-later WITH GCC-exception-2.0`, while some use MIT or Apache-2.0.
Consult maintainers before changing a file's license identifier.

The core library must remain portable across supported operating systems and
embedded platforms. Keep operating-system-specific headers and code out of core
library files; platform-specific implementations belong in `ports/`. Include
`bacnet/bacdef.h` first in project headers. It includes
`bacnet/basic/sys/platform.h`, the shared libc and compiler portability layer;
put reusable compatibility abstractions there rather than duplicating them
throughout the codebase. Use `bacnet/config.h` as the central location for
project configuration defines. Product-specific settings can be supplied in a
local `bacnet-config.h` or through the build configuration, as documented in
`config.h`.

Prefer the helper functions that the library already provides over the
standard C library functions that have gotchas, and review the headers in
`src/bacnet/` and `src/bacnet/basic/sys/` for an existing helper before
writing new code. The helpers handle NULL pointers, buffer limits, NUL
termination, number conversion errors, and functions that are missing or
differ between the supported C standards, compilers, and platforms. The
`bacstr.h` module has replacements for most of the string functions. For
example:
- `bacnet_strncpy()` instead of `strcpy()` and `strncpy()`. It terminates the
  destination, which `strncpy()` does not when the source is too long.
- `bacnet_strnlen()` instead of `strnlen()`, which is not in every libc.
- `bacnet_strcmp()` instead of `strcmp()`, and `bacnet_stricmp()` instead of
  `stricmp()` and `strcasecmp()`, which are not standard C. Both accept NULL.
- `bacnet_strdup()` instead of `strdup()`, which is not standard C.
- `bacnet_snprintf()` instead of `sprintf()` and `strcat()`. It formats at an
  offset in the buffer, and limits the returned length to the size of the
  buffer, unlike `snprintf()`, which returns the length that it wanted to write.
- `bacnet_strtoul()`, `bacnet_strtol()`, `bacnet_strtod()`, and
  `bacnet_string_to_uint32()` and its siblings instead of `atoi()`, `atof()`,
  and an unchecked `strtol()`. They return false for text that is not a number,
  is out of range, or has extra characters.

Other modules follow the same idea. For example, `memcopy()` in `memcopy.h`
copies only when the data fits in the destination buffer, and the encode and
decode functions in `bacdcode.h`, `bacint.h`, and `bacreal.h` do not depend on
byte order or alignment, unlike a cast of a buffer to a wider integer or
floating-point type.

Some helpers have return values or ownership rules that are easy to miss:
- `Keylist_Delete()` frees the list nodes and the list storage. It does not
  free the data in the nodes. Free data that is allocated on the heap with
  `Keylist_Data_Free()` or with your own cleanup code before you delete the
  list.
- `days_since_epoch()` returns 0 for a date that is not valid or is out of
  range. It also returns 0 for January 1 of the epoch year. Validate the date
  before you use the result, and do not use 0 as an error value.
- `bacnet_array_write()` and `bacnet_array_write_resizable()` reject an
  element index that is larger than the array size. They resize the array on
  a write of the whole array, or return an INVALID_ARRAY_SIZE error when the
  array size is fixed.

The application layer uses standard C structures with function pointers and
callbacks for its object-oriented patterns.

## Naming Conventions

New files should be named in all lowercase snake_case (write_group.c),
although there is precedent for no underscores (whois.c, iam.c) or BACnet
standard name acronyms (rpm.c, npdu.c, apdu.c).

New functions should be named in snake_case_with_underscores using
`bacnet_` as a prefix for core BACnet modules, followed by the module name,
and using a verb suffix to describe the function's action.
From left to right the name would read general to specific.
For example:
`bacnet_address_copy()` - copy an address
`bacnet_address_from_ascii()` - create an address from an ASCII string
`bacnet_address_to_ascii()` - create an ASCII string from an address

Although there is precedent for names prefixed with the BACnet defined
name, such as `whois_request_encode`, using `bacnet_` prefix integrates
easier into larger project namespaces.

Functions in the `basic/object` and `basic/service` tree are typically
named in mixed case Snake_Case to indicate that they are example user
functions.

BACnet ASN.1 types are typically defined in the standard using
CamelCase and are likewise defined in the code enums and structs
using the same name as used in the standard, albeit in Snake_Case.
Most BACnet complex data types are typedef'd using
uppercase names in SNAKE_CASE. For example:
```c
/* BACnetDate */
typedef struct BACnet_Date {
    uint16_t year; /* AD */
    uint8_t month; /* 1=Jan */
    uint8_t day; /* 1..31 */
    uint8_t wday; /* 1=Monday-7=Sunday */
} BACNET_DATE;
```

All BACnet enumerations from the ASN.1 standard are defined in bacenum.h and
mirror the naming convention from the BACnet standard. Enumerations always
define and include the integer value as expressed in the standard.
The typedef name is written in ALL uppercase. The suffix `_MAX` is
appended to indicate the maximum value which is used for array sizing,
loop bounds, or range validation. For example:
```c
typedef enum BACnetSuccessFilter {
    BACNET_SUCCESS_FILTER_ALL = 0,
    BACNET_SUCCESS_FILTER_SUCCESS_ONLY = 1,
    BACNET_SUCCESS_FILTER_FAILURES_ONLY = 2,
    BACNET_SUCCESS_FILTER_MAX = 3
} BACNET_SUCCESS_FILTER;
```

Alternate suffix for enumerations that have vendor defined ranges include
`_RESERVED_MIN`, `_RESERVED_MAX`, `_PROPRIETARY_MIN`, and `_PROPRIETARY_MAX`.
For example:
```c
typedef enum BACnetAuthenticationDisableReason {
    AUTHENTICATION_NONE = 0,
    AUTHENTICATION_DISABLED = 1,
    AUTHENTICATION_DISABLED_LOST = 2,
    AUTHENTICATION_DISABLED_STOLEN = 3,
    AUTHENTICATION_DISABLED_DAMAGED = 4,
    AUTHENTICATION_DISABLED_DESTROYED = 5,
    AUTHENTICATION_DISABLED_MAX = 6,
    AUTHENTICATION_DISABLED_RESERVED_MIN = 6,
    AUTHENTICATION_DISABLED_RESERVED_MAX = 63,
    /* Enumerated values 0-63 are reserved for definition by ASHRAE.
       Enumerated values 64-65535 may be used by others subject to
       the procedures and constraints described in Clause 23. */
    AUTHENTICATION_DISABLED_PROPRIETARY_MIN = 64,
    AUTHENTICATION_DISABLED_PROPRIETARY_MAX = 65535
} BACNET_AUTHENTICATION_DISABLE_REASON;
```

Most BACnet enumerations have a text equivalent in bactext.c module
that is used for EPICS, printing, logging, and parsing. For example:
```c
static INDTEXT_DATA bactext_audit_level_names[] = {
    /* BACnetAuditLevel enumerations */
    { AUDIT_LEVEL_NONE, "none" },
    { AUDIT_LEVEL_AUDIT_ALL, "audit-all" },
    { AUDIT_LEVEL_AUDIT_CONFIG, "audit-config" },
    { AUDIT_LEVEL_DEFAULT, "default" },
    { 0, NULL }
};
```
