# Contributing to BACnet Stack

Thank you for your interest in contributing to the BACnet stack!
Please review the following guidelines for contributing new code
or documentation to the project.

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

1. Inspect the staged and unstaged changes with `git status` and `git diff`.
2. Check the changes against the code, platform, and naming guidance in this
   document. Fix any violations before you commit the change.
3. Do not edit CHANGELOG.md with a feature or bug fix unless the maintainers
   request the update.
4. Run `pre-commit run --files <changed files>`. Keep the changes consistent
   with `.clang-format`. Review and stage any formatting changes, then run the
   hooks again until they pass.
5. Build the project and run the tests that cover the change. Add or update
   tests under `test/` when practical.
6. Use a topic branch. If the current branch is `master` or another shared
   branch, create a branch with `git switch -c <name>`. Use the branch naming
   rules below.
7. Stage only the files that belong to the change. Do not stage unrelated or
   generated files.
8. Commit the staged files with a subject, body, and sign-off that follow the
   commit message rules below.

When a hook, build, or test fails, fix the failure within the scope of the
change. Do not commit the change if the failure remains unresolved.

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
  Keep the subject concise and use the imperative mood.
- Write a required body that explains what the change does and why it is
  needed. Include the root cause, context, or architectural effect. Use the
  imperative present tense and ASD-STE100 Simplified Technical English.
- Write a sign-off with a real name and a real, active email address.
  Pseudonyms and GitHub `no-reply` addresses fail the automated CI checks.
- Append a PR number as `(#<PR>)` to the subject only when the number is known.

The PR title and description must match this commit message template. The PR
title and description are used in the merge commit as the only commit
message, so the PR title is the subject line and the PR description is the
body and sign-off.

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

## Code and Platform Guidelines

Keep code compatible with the supported C standards listed above; do not
introduce language features that break older supported standards unless
required. Declare local variables at the start of a function or block, before
executable statements, to follow the project's C89 style. Initialize variables
meaningful default is available, and ensure every variable is assigned before
it is read; do not rely on implicit initialization. Use explicit parentheses
around each independent comparison in compound `if` conditions, even when
operator precedence makes them optional. Prefer `if`/`else` blocks over ternary
operators when they make the control flow clearer and easier to read. Preserve
existing SPDX license identifiers in source and header files. Header files
under `src/bacnet/` typically use `MIT`; most C source files use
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

Functions in the `basic/object` and `basic/service` tree are typcially
named in mixed case Snake_Case to indicate that they are example user
functions.

BACnet ASN.1 types are typically defined in the standard using
CamelCase and are likewise defined in the code enums and structs
using the same name as used in the standard, albeit in Snake_Case.
Most (all?) of the BACnet complex data types are typedef'd using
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
The typedef name is written in in ALL uppercase. The suffix `_MAX` is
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
