# Conformance test with BACpicker

[BACpicker](https://github.com/bacnet-stack/bacpicker) is a Python tool that
runs the tests of ANSI/ASHRAE 135.1-2023, the method of test for conformance
to BACnet, against a BACnet/IP device. It is built on BACpypes3.

`run_bacpicker.py` starts the `bacserv` demo server on the loopback
interface and runs BACpicker against it. BACpicker sends its requests
directly to the server (`--target` and `--unicast`). It also registers with
the server as a foreign device (`--bbmd`), so that it receives the
broadcasts that the server sends, such as the I-Have. Without the
registration, the Who-Has tests fail because the tester never receives the
I-Have. The test needs no root privileges or network access to run. It is
separate from the [integration tests](../integration/README.md), because it
needs BACpicker, which is not in the Python standard library.

## Known failures

`bacserv` does not pass every 135.1 test yet. The tests that are known to
fail or to have an error are in [known-failures.json](known-failures.json).
BACpicker reported each of them. Not all of them are analyzed: an entry can
be a defect of `bacserv`, a limit of BACpicker, or a limit of the loopback
setup. The test run fails when

* a test fails that is not in that file. This is a regression.
* a test in that file passes. Remove it from the file, so that the file
  stays accurate.

A test in that file that is skipped is not an error.

The file is for the apps that `make` builds into `bin/`. That is what
`make compliance` and the CTest test run. The apps from the root CMake
project, with its default options, give other results, and the test then
reports them as regressions or as tests to remove from the file. That
`bacserv` sends no COV notifications, because it is built with `BAC_ROUTING`,
so the tests 9.10.1.1, 9.10.1.2, 9.10.1.3, and 9.10.1.6 fail. It also has no
Notification Class object, because it is built without `INTRINSIC_REPORTING`.

The test 9.22.1.1 fails with the `make` build, and the cause is BACpicker.
It writes to element 1 of the Priority array of the Notification Class
object. That value is 255, so BACpicker writes 256, and `bacserv` rejects it
with `value-out-of-range`, which is correct.

After you fix `bacserv`, or after you change the BACpicker version in
[requirements.txt](requirements.txt), write the file again from the results
of a run and review the change with `git diff`:

```sh
python3 test/compliance/run_bacpicker.py --bin-dir bin --update-baseline
```

The version of BACpicker is pinned in `requirements.txt`, so that a run
gives the same results every time.

## Run

With Make, the `compliance` recipe of the root Makefile builds the apps
(`make apps`, which puts them in `bin/`), installs BACpicker in the virtual
environment `.venv-bacpicker` if it is not there yet, and runs the test.
Installing BACpicker needs network access:

```sh
make compliance
make COMPLIANCE_OPTIONS="--no-writes" compliance
```

`COMPLIANCE_OPTIONS` gives more arguments to `run_bacpicker.py`, and
`BACPICKER_VENV` selects another virtual environment. The reports are in
`bacpicker-reports`. Delete the virtual environment to install BACpicker
again, for example after you change its version in
[requirements.txt](requirements.txt).

To run the script yourself, build the apps first with `make`. Install
BACpicker in a virtual environment once. This needs network access:

```sh
python3 test/compliance/run_bacpicker.py --bin-dir bin --venv .venv-bacpicker --install
```

Later runs find BACpicker in the same virtual environment, in `$BACPICKER`,
in `--bacpicker`, or in `PATH`:

```sh
python3 test/compliance/run_bacpicker.py --bin-dir bin --venv .venv-bacpicker
```

The reports of BACpicker (`report.json`, `report.junit.xml`, `report.epics`,
and the console log) and the generated EPICS (`iut.tpi`) are in
`bacpicker-reports`, or in the `--report-dir` that you give. The
tests that write to the server are on, because the server is a new temporary
instance. Use `--no-writes` to turn them off.

The exit code is 0 when there are no regressions, 1 when there is a
regression or a failure of the test setup, and 77, which is "skipped", when
BACpicker or the apps are not found.

To run only some tests, give BACpicker the arguments after `--`. The known
failures of the tests that do not run are ignored:

```sh
python3 test/compliance/run_bacpicker.py --bin-dir bin --venv .venv-bacpicker -- -i '9.18.*'
```

With CTest, turn the test on when you configure the unit tests, and select
it with the label:

```sh
cmake -S test -B test/build -DBACNET_TEST_COMPLIANCE=ON \
      -DBACNET_APPS_BIN_DIR=$PWD/bin
ctest --test-dir test/build -L compliance --output-on-failure
```

Add `-DBACNET_TEST_COMPLIANCE_INSTALL=ON` to let the test install BACpicker
in `test/build/bacpicker-venv` with pip.

## The EPICS

Before the tests, BACpicker reads the server and writes an EPICS for it
(`--generate-epics`). The EPICS lists the BIBBs that the server appears to
support. The tests 5(a) to 5(f) of clause 5 check the BIBBs, so they need
it. The run keeps the EPICS as `iut.tpi` in the report directory. To use an
EPICS that you edited, for example with the BIBBs that the product claims,
give it with `--epics FILE`.

## Not covered yet

BACpicker skips the tests that need a set-up that it cannot make by itself,
for example the tests of the File services that need the known image of a
file. They show as SKIP in the report.
