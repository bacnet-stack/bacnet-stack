# Integration tests for the demo apps

These tests run the demo client apps against the demo server apps, on one
host, to check that the apps work together end to end. They also run every
demo app by itself, to check that it starts and prints its version. They use
only the Python 3 standard library.

| Test class | What it checks |
| --- | --- |
| `OptionTests` | Every demo app prints its version with `--version`, and its usage with `--help`. This is all that the apps that need hardware can do. |
| `AppListTests` | Every app that a Makefile in `apps/` builds is in `ALL_APPS` in `test_apps.py`, so that `OptionTests` runs it |
| `Smoke_*` | Who-Is, ReadProperty, ReadPropertyMultiple, and errors, for `bacserv`, `bacbasic`, `bacmini`, `bacdiscover`, `bacgateway`, and `bacgateway2` |
| `BacservTests` | WriteProperty, WritePropertyMultiple, CreateObject, DeleteObject, and EPICS |
| `ServiceTests` | One service for each client app, with `bacserv`: Who-Has, ReadRange, GetAlarmSummary, GetEventInformation, DeviceCommunicationControl, ConfirmedPrivateTransfer, SubscribeCOV, the BBMD tables, a raw APDU, and the apps that send a message and exit, such as `bacts`, `bacucov`, and `bacupt`. `bacpoll` polls `bacserv`. |
| `RoutingTests` | The network layer apps `bacwir` and `bacinitr`, with the `bacgateway` router |
| `LocalToolTests` | The apps that need no BACnet device: `mstpcrc`, `bacts --now`, and `mstpcap --extcap-interfaces` |
| `FileObjectTests` | The File object Description is text, and no BACnet service can change which file the object serves |
| `BackupRestoreTests` | A backup and a restore of the Device with `bacrd`, `bacarf`, and `bacawf`, and `dmbrcap` on the backup |

The File object tests fail on a build that has the old behavior, where
a WriteProperty to the Description selected the file.

A test is skipped when its app is not built. The skip says which app is
missing. It is also skipped when the demo server was built without the
service, such as GetAlarmSummary, which needs `INTRINSIC_REPORTING`, and for
the apps in `NO_HELP`, which do not implement `--help`. A server built with
`BAC_ROUTING`, which is the default of the CMake build, acknowledges a
SubscribeCOV request but sends no notification, so `test_subscribe_cov` fails
with it.

When you add a demo app, add it to `ALL_APPS` in `test_apps.py`. Add a test
for it to `ServiceTests`, or to a new class, when it can run against a demo
server on the loopback interface.

## Run

With Make, the `integration` recipe of the root Makefile builds the apps
(`make apps`, which puts them in `bin/`) and runs the tests:

```sh
make integration
make INTEGRATION_OPTIONS="-k backup -v" integration
```

`INTEGRATION_OPTIONS` goes to `unittest`. `make apps` does not build
`bacgateway`, `bacgateway2`, the routers, or the apps that need other
libraries or hardware. The tests of those apps are skipped unless the apps
are in `bin/` too.

To run the script yourself, build the apps first, with `make` (the apps go to
`bin/`) or with the root CMake project (the apps go to the build directory).
Then run:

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
takes 3 seconds and not 9. A test that runs an app that waits for a reply that
the demo server does not send makes it 200 ms.
