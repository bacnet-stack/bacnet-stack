# Integration tests for the demo apps

These tests run the demo client apps against the demo server apps, on one
host, to check that the apps work together end to end. They use only the
Python 3 standard library.

| Test class | What it checks |
| --- | --- |
| `Smoke_*` | Who-Is, ReadProperty, ReadPropertyMultiple, and errors, for `bacserv`, `bacbasic`, `bacmini`, `bacgateway`, and `bacgateway2` |
| `BacservTests` | WriteProperty, WritePropertyMultiple, CreateObject, DeleteObject, and EPICS |
| `FileObjectTests` | The File object Description is text, and no BACnet service can change which file the object serves |
| `BackupRestoreTests` | A backup and a restore of the Device with `bacrd`, `bacarf`, and `bacawf` |

The File object tests fail on a build that has the old behavior, where
a WriteProperty to the Description selected the file.

## Run

Build the apps first, with `make` (the apps go to `bin/`) or with the root
CMake project (the apps go to the build directory). Then run:

```sh
python3 test/integration/test_apps.py --bin-dir bin
python3 test/integration/test_apps.py --bin-dir build -k backup -v
```

Other arguments go to `unittest`. The exit code is 77, which is
"skipped", when the apps are not built or the platform is not Linux, macOS,
or BSD.

With CTest, turn the tests on when you configure the unit tests, and select
them with the label:

```sh
cmake -S test -B test/build -DBACNET_TEST_INTEGRATION=ON \
      -DBACNET_APPS_BIN_DIR=$PWD/bin
ctest --test-dir test/build -L integration --output-on-failure
```

The tests are off by default, because the apps must be built first.

## How the apps find each other

A client and a server on one host cannot share UDP port 47808, and BACnet/IP
broadcast does not work on the loopback interface. So each test server
listens on its own free UDP port and is the BBMD. The client apps register
with it as a foreign device (`BACNET_BBMD_ADDRESS`, `BACNET_BBMD_PORT`) from
their own free UDP port. The BBMD forwards the Who-Is and the I-Am as
unicast. The tests need no root privileges, network namespaces, or extra
network interfaces, and they send nothing on a real network.

Each test that changes a server starts a new server in a new temporary
directory. The servers stop when the tests end. On Linux they also stop if
the test run is killed. `BACNET_APDU_TIMEOUT` is 1000 ms, so that `bacwi`
takes 3 seconds and not 9.
