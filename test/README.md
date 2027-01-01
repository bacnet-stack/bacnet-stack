# BACnet Stack Verification and Validation Testing

CMake and C99 are used for the verification and validation testing.

## Unit Test Conventions

The `test/` folder structure follows the `src/` folder structure. Place tests
for a library module under the corresponding path in `test/`; when adding a
new test directory, register it in `test/CMakeLists.txt` and follow a nearby
test directory's layout.

Use the `src/` directory as the include root for library headers. Include them
with the `bacnet/` prefix, such as `#include <bacnet/cov.h>`, rather than using
relative paths.

The tests use the customized Zephyr `ztest` framework in `test/ztest/`, which
also provides FFF mocking macros. Include `<zephyr/ztest.h>` and use the
`zassert_*` macros for assertions. These macros accept a format string and
arguments for failure details; pass `NULL` when no message is needed. Support
both ztest APIs with `#if defined(CONFIG_ZTEST_NEW_API)` where applicable, and
use existing tests as examples. Tests may also use standard `assert()` when
appropriate.

## Testing in the Github workflow pipeline with Makefile

The Makefile 'test' recipe is used for the CMake recipe used in the pipeline.

The 'retest' can be used to re-build the test.

Changing to the test/build folder and running 'make test' can show
more details about a failing build or failing test. Running the actual
test by running ./test/build/bacnet/.../test_xyz has more detailed
results of running the test.

## Testing with VS Code with CMake extension and C/C++ build tools

* Open the test/ folder as a workspace.
* The folder structure follows the src/bacnet folder structure.
* Configure the CMake extension to use the C/C++ build tools kit.
* Configure the CMake extension to use the Debug build type.
* Build each or 'all' project using the CMake extension.
* Each unit or verification test can be build individually.
* The LCOV Cmake recipe will create Line-of-Code Coverage that
  can be viewed in a browser starting at test/build/lcoverage/index.html
* The CTest extension can also be used to run the tests.

## Validation and Unit Testing with CTest or ztest

* The ctest suite is used from cmake managing the tests. Add new test
  files following the src/bacnet folder structure into the CMakeLists.txt
  file.  Copy and existing test folder at the same folder depth to start.
* The ztest framework (from Zephyr) has been ported to use in the tests
  and includes the fff mocking macros. The zassert_x() macros include a
  formatted print as the last argument so that print style debug can be
  used to show values that fail which aids in writing a test.
* Tests can also be written without the zassert_x() macros by including
  assert.h and using the assert() macro.

## Use pre-commit tools for changes and additions

* This library uses 'pre-commit' tools to format the files.
* Run pre-commit after staging a file and before committing
  to avoid pipeline build failures.
* If a file fails pre-commit checking, the file will be re-formated
  correctly by the pre-commit tool. Add the fixed file to the staged
  files and run pre-commit again.

## Integration tests with the demo apps

The `integration/` folder has Python tests that run the demo client apps
against the demo server apps on the loopback interface. The Makefile
'integration' recipe builds the apps and runs the tests with
`make integration`. With CTest, the tests are off by default, because the
apps must be built first. Turn them on with `-DBACNET_TEST_INTEGRATION=ON`
and run them with `ctest -L integration`.
See [integration/README.md](integration/README.md).

## Conformance test with BACpicker

The `compliance/` folder has a Python test that runs BACpicker, a tool for
the tests of ANSI/ASHRAE 135.1, against the `bacserv` demo server. The
Makefile 'compliance' recipe builds the apps, installs BACpicker, and runs
the test with `make compliance`. With CTest, the test is off by default,
because it needs BACpicker and the built apps. Turn it on with
`-DBACNET_TEST_COMPLIANCE=ON` and run it with `ctest -L compliance`.
See [compliance/README.md](compliance/README.md).
