#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Integration tests that run the demo client apps against the demo servers.

Each server runs on its own loopback UDP port and is the BBMD for the client
apps, which register with it as a foreign device (see bacnet_itest.py).
The tests use the built apps, so build them first (make, or the root CMake
project), and tell the tests where they are:

    python3 test_apps.py --bin-dir /path/to/apps

Any other argument goes to unittest, for example -k backup or -v.
The exit code is 77 (skipped) when the apps are not built or the platform
cannot run the tests.
"""
import argparse
import functools
import os
import pathlib
import re
import sys
import time
import unittest
from unittest import mock

import bacnet_itest as itest

BIN_DIR = itest.default_bin_dir()
INSTANCE = itest.DEVICE_INSTANCE
REINIT_PASSWORD = "filister"
# the ReinitializeDevice states used for backup and restore
START_BACKUP, END_BACKUP, START_RESTORE, END_RESTORE = 2, 3, 4, 5
# the object type enumeration values; bacdo only accepts numbers
ANALOG_VALUE = 2
# tag 4 is REAL, tag 7 is CharacterString
TAG_REAL, TAG_CHARACTER_STRING = 4, 7
# the property enumeration value that bacwpm takes
PROP_PRESENT_VALUE = 85

SERVER_APPS = (
    "bacserv",
    "bacbasic",
    "bacmini",
    "bacdiscover",
    "bacgateway",
    "bacgateway2",
)
# bacmini is the minimal server and does not implement ReadPropertyMultiple
NO_READ_PROPERTY_MULTIPLE = ("bacmini",)
CLIENT_APPS = (
    "bacwi",
    "bacrp",
    "bacrpm",
    "bacwp",
    "bacwpm",
    "bacco",
    "bacdo",
    "bacarf",
    "bacawf",
    "bacrd",
    "bacepics",
)
# Every demo app that the Makefiles in apps/ build. The tests run each of them
# with --version and --help, and AppListTests fails when a Makefile builds an
# app that is not listed here. Apps that cannot run in the test setup, such as
# the MS/TP and hardware apps, are still checked with --version.
ALL_APPS = """
    bacabort bacackalarm bacale bacapdu bacarf bacawf bacbasic bacblinkt bacco
    bacdcc bacdiscover bacdo bacepics bacerror bacevent bacgas bacgateway
    bacgateway2 bacge baciam baciamr bacinitr bacmini bacnni bacpiface bacpoll
    bacpt bacrbdt bacrd bacrfdt bacrle bacrp bacrpm bacrr bacschub bacscov
    bacserv bacts bacucov bacuevent bacupt bacwbdt bacwg bacwh bacwhoami bacwi
    bacwinn bacwir bacwp bacwpm bacyouare dmbrcap modbusgw mstpcap mstpcrc
    mstpsnap router router-ipv6 router-mstp
""".split()
# the GUI app and the fuzzing apps, which need GTK or a fuzzing compiler
NOT_TESTED = ("bacdiscover-gtk", "fuzz-afl", "fuzz-libfuzzer")
# the apps that do not print their usage and exit with 0 for --help
NO_HELP = ("bacpiface",)
# For the client apps that wait for replies that the demo server does not send,
# and that wait for more replies after the first. The default wait is 3 seconds.
SHORT_WAIT = {"BACNET_APDU_TIMEOUT": "200"}
BACKUP_FILE_CONTENT = b"HELLO-BACKUP-FILE\n"
SECRET_FILE_CONTENT = b"TOP-SECRET\n"


def needs(*apps):
    """Skip a test when one of the apps is not built."""

    def decorator(test):
        @functools.wraps(test)
        def wrapper(self, *args, **kwargs):
            missing = itest.missing_apps(BIN_DIR, apps)
            if missing:
                self.skipTest("not built in %s: %s" % (BIN_DIR, " ".join(missing)))
            return test(self, *args, **kwargs)

        return wrapper

    return decorator


class ServerTestCase(unittest.TestCase):
    """Starts a server for the tests of a class, or for each test."""

    app = "bacserv"
    files = None
    # start a new server for each test, so that tests that change the
    # server cannot affect each other
    per_test = False
    server = None

    @classmethod
    def new_server(cls):
        return itest.Server(BIN_DIR, app=cls.app, files=cls.files)

    @classmethod
    def setUpClass(cls):
        missing = itest.missing_apps(BIN_DIR, [cls.app] + list(CLIENT_APPS))
        if missing:
            raise unittest.SkipTest("not built in %s: %s" % (BIN_DIR, " ".join(missing)))
        if not cls.per_test:
            cls.server = cls.new_server()
            cls.addClassCleanup(cls.server.cleanup)
            cls.server.start()

    def setUp(self):
        if self.per_test:
            self.server = self.new_server()
            self.addCleanup(self.server.cleanup)
            self.server.start()

    def run_app(self, app, *args, **kwargs):
        return self.server.run(app, *args, **kwargs)

    def describe(self, result, reason):
        log = "\n".join(self.server.log().splitlines()[-20:])
        return "%s\n%s\n--- server log (tail) ---\n%s" % (reason, result, log)

    def assert_ok(self, result, text=None):
        """The app ended with rc 0 and printed the text, if given."""
        if result.returncode != 0 or (text is not None and text not in result.text):
            self.fail(self.describe(result, "expected rc=0 and %r" % (text,)))
        return result

    def assert_error(self, result, text):
        """The app ended with an error and printed the text."""
        if result.returncode == 0 or text not in result.text:
            self.fail(self.describe(result, "expected an error with %r" % (text,)))
        return result

    def assert_logged(self, text, since):
        """The server logged the text after the offset, which is a log length."""
        if not self.server.wait_for_log(text, since):
            tail = "\n".join(self.server.log().splitlines()[-20:])
            message = "the server did not log %r" % (text,)
            self.fail("%s\n--- server log (tail) ---\n%s" % (message, tail))

    def skip_if_unrecognized(self, result, service):
        """Skip the test when the server was built without the service."""
        if "Unrecognized Service" in result.text:
            self.skipTest("%s does not implement %s" % (self.app, service))

    def read(self, object_type, instance, prop):
        """ReadProperty and return the value text."""
        result = self.run_app("bacrp", INSTANCE, object_type, instance, prop)
        return self.assert_ok(result).stdout.strip()

    def write(self, object_type, instance, prop, tag, value):
        """WriteProperty without a priority."""
        result = self.run_app(
            "bacwp", INSTANCE, object_type, instance, prop, 0, -1, tag, value
        )
        return self.assert_ok(result, "WriteProperty Acknowledged!")


class SmokeTests:
    """Basic services of the demo servers."""

    def test_who_is_finds_the_device(self):
        result = self.assert_ok(self.run_app("bacwi", INSTANCE), "Total Devices: 1")
        self.assertRegex(result.stdout, r"(?m)^\s*%d\s+7F:00:00:01:" % INSTANCE, result)

    def test_read_property(self):
        self.assertEqual(
            self.read("device", INSTANCE, "object-identifier"), "(device, %d)" % INSTANCE
        )
        self.assertEqual(self.read("device", INSTANCE, "object-type"), "device")
        self.assertEqual(self.read("device", INSTANCE, "vendor-identifier"), "260")

    def test_read_property_multiple(self):
        if self.app in NO_READ_PROPERTY_MULTIPLE:
            self.skipTest("%s does not implement ReadPropertyMultiple" % self.app)
        result = self.run_app(
            "bacrpm", INSTANCE, "device", INSTANCE, "object-type,protocol-version"
        )
        self.assert_ok(result, "object-type: device")
        self.assertIn("protocol-version: 1", result.stdout, result)

    def test_object_list_has_the_device(self):
        value = self.read("device", INSTANCE, "object-list")
        self.assertIn("(device, %d)" % INSTANCE, value)

    def test_unknown_object_is_an_error(self):
        result = self.run_app("bacrp", INSTANCE, "analog-input", 4194302, "object-name")
        self.assert_error(result, "unknown-object")


def _smoke_class(app):
    return type("Smoke_" + app, (SmokeTests, ServerTestCase), {"app": app})


for _app in SERVER_APPS:
    globals()["Smoke_" + _app] = _smoke_class(_app)


class BacservTests(ServerTestCase):
    """Services of the full demo server that change objects."""

    per_test = True

    def test_write_property_round_trip(self):
        self.write("analog-value", 1, "present-value", TAG_REAL, 12.5)
        self.assertEqual(self.read("analog-value", 1, "present-value"), "12.500000")

    def test_write_property_multiple_round_trip(self):
        result = self.run_app(
            "bacwpm",
            INSTANCE,
            "analog-value",
            1,
            PROP_PRESENT_VALUE,
            16,
            TAG_REAL,
            33.25,
        )
        self.assert_ok(result)
        self.assertEqual(self.read("analog-value", 1, "present-value"), "33.250000")

    def test_create_and_delete_object(self):
        created = self.run_app("bacco", INSTANCE, "analog-value", 99)
        self.assert_ok(created, '"error-code": "success"')
        self.assertEqual(self.read("analog-value", 99, "object-name"), '"ANALOG-VALUE-99"')
        deleted = self.run_app("bacdo", INSTANCE, ANALOG_VALUE, 99)
        self.assert_ok(deleted, '"error-code": "success"')
        gone = self.run_app("bacrp", INSTANCE, "analog-value", 99, "object-name")
        self.assert_error(gone, "unknown-object")
        again = self.run_app("bacdo", INSTANCE, ANALOG_VALUE, 99)
        self.assert_error(again, "unknown-object")

    def test_epics_lists_the_objects(self):
        result = self.run_app("bacepics", INSTANCE, timeout=60)
        self.assert_ok(result, "(file, 1)")


class FileObjectTests(ServerTestCase):
    """The File object description is text, and the pathname is not a property.

    The pathname of File 1 is set by the server application. Remote clients
    must never be able to read it, or to change which file the object serves.
    """

    per_test = True
    files = {
        "files/backup_1.bin": BACKUP_FILE_CONTENT,
        "files/secret.txt": SECRET_FILE_CONTENT,
    }

    def read_file(self, instance):
        """AtomicReadFile into a local file and return its content."""
        local = self.server.client_dir / ("file-%d.bin" % instance)
        if local.exists():
            local.unlink()
        self.assert_ok(self.run_app("bacarf", INSTANCE, instance, local.name))
        return local.read_bytes()

    def test_description_is_not_the_pathname(self):
        self.assertEqual(self.read("file", 1, "description"), '""')

    def test_file_content_is_served(self):
        self.assertEqual(self.read_file(1), BACKUP_FILE_CONTENT)
        self.assertEqual(self.read("file", 1, "file-size"), str(len(BACKUP_FILE_CONTENT)))

    def test_description_write_does_not_retarget_the_file(self):
        for text in ("files/secret.txt", "secret.txt", "/etc/hostname", "../secret.txt"):
            with self.subTest(description=text):
                self.write("file", 1, "description", TAG_CHARACTER_STRING, text)
                self.assertEqual(self.read("file", 1, "description"), '"%s"' % text)
                self.assertEqual(self.read_file(1), BACKUP_FILE_CONTENT)

    def test_created_file_object_has_no_file(self):
        created = self.run_app("bacco", INSTANCE, "file", 2)
        self.assert_ok(created, '"error-code": "success"')
        # a remote client can name any path, but it is only text
        self.write("file", 2, "description", TAG_CHARACTER_STRING, "files/secret.txt")
        self.assertEqual(self.read("file", 2, "file-size"), "0")
        self.assertEqual(self.read_file(2), b"")
        upload = self.server.client_dir / "upload.bin"
        upload.write_bytes(b"DATA")
        denied = self.run_app("bacawf", INSTANCE, 2, upload.name)
        self.assertIn("file-access-denied", denied.text, denied)
        files = self.server.server_dir / "files"
        self.assertEqual(
            sorted(p.name for p in files.iterdir()), ["backup_1.bin", "secret.txt"]
        )
        self.assertEqual((files / "secret.txt").read_bytes(), SECRET_FILE_CONTENT)


class BackupRestoreTests(ServerTestCase):
    """Device backup and restore with a configuration File object."""

    per_test = True
    files = {"files/backup_1.bin": BACKUP_FILE_CONTENT}

    def state(self):
        return self.read("device", INSTANCE, "backup-and-restore-state")

    def reinitialize(self, state):
        result = self.run_app("bacrd", INSTANCE, state, REINIT_PASSWORD)
        self.assert_ok(result, "ReinitializeDevice Acknowledged!")

    def wait_for_state(self, expected, seconds=10):
        deadline = time.monotonic() + seconds
        while self.state() != expected:
            self.assertLess(time.monotonic(), deadline, "state is not " + expected)
            time.sleep(0.2)

    def test_backup_and_restore_round_trip(self):
        self.assertEqual(self.read("device", INSTANCE, "configuration-files"), "(file, 1)")
        self.assertEqual(self.state(), "idle")
        self.write("analog-value", 1, "present-value", TAG_REAL, 12.5)
        self.write("file", 1, "description", TAG_CHARACTER_STRING, "my description")

        self.reinitialize(START_BACKUP)
        self.assertEqual(self.state(), "performing-a-backup")
        image = self.server.client_dir / "backup.bin"
        self.assert_ok(self.run_app("bacarf", INSTANCE, 1, image.name))
        self.reinitialize(END_BACKUP)
        self.assertEqual(self.state(), "idle")
        self.assertGreater(image.stat().st_size, 0)

        self.write("analog-value", 1, "present-value", TAG_REAL, 99.0)
        self.write("file", 1, "description", TAG_CHARACTER_STRING, "changed after backup")

        self.reinitialize(START_RESTORE)
        self.assertEqual(self.state(), "performing-a-restore")
        self.assert_ok(self.run_app("bacawf", INSTANCE, 1, image.name))
        self.reinitialize(END_RESTORE)
        self.wait_for_state("idle")

        # the backed up values are restored, and File 1 is still the file
        self.assertEqual(self.read("analog-value", 1, "present-value"), "12.500000")
        self.assertEqual(self.read("file", 1, "description"), '"my description"')
        served = self.server.client_dir / "served.bin"
        self.assert_ok(self.run_app("bacarf", INSTANCE, 1, served.name))
        self.assertEqual(served.read_bytes(), image.read_bytes())
        self.assertEqual(
            (self.server.server_dir / "files" / "backup_1.bin").read_bytes(),
            image.read_bytes(),
        )

    @needs("dmbrcap")
    def test_backup_converts_to_a_capture_file(self):
        self.reinitialize(START_BACKUP)
        image = self.server.client_dir / "backup.bin"
        self.assert_ok(self.run_app("bacarf", INSTANCE, 1, image.name))
        self.reinitialize(END_BACKUP)
        result = self.run_app("dmbrcap", image.name)
        self.assertRegex(result.stdout, r"wrote [1-9]\d* packets", result)
        captures = list(self.server.client_dir.glob("dmbr_*.cap"))
        self.assertEqual(len(captures), 1, result)
        self.assertGreater(captures[0].stat().st_size, 0)


class OptionTests(unittest.TestCase):
    """Each demo app runs by itself, and prints its version and its usage.

    This is all that the apps that need hardware or a special server can do.
    """

    def run_option(self, app, option):
        """Run the app with the option, which makes it print and exit with 0."""
        if itest.missing_apps(BIN_DIR, [app]):
            self.skipTest("not built in %s: %s" % (BIN_DIR, app))
        result = itest.run_app(BIN_DIR, app, option)
        if result.timed_out or result.returncode != 0:
            self.fail("%s did not exit with 0\n%s" % (option, result))
        return result

    def check_version(self, app):
        result = self.run_option(app, "--version")
        first_line = result.stdout.splitlines()[0] if result.stdout.strip() else ""
        name, _, version = first_line.rpartition(" ")
        # the router prints the path that it was started with
        self.assertEqual(os.path.basename(name), app, result)
        self.assertRegex(version, r"^\d+\.\d+\.\d+", result)

    def check_help(self, app):
        if app in NO_HELP:
            self.skipTest("%s does not implement --help" % app)
        result = self.run_option(app, "--help")
        self.assertIn(app, result.text, result)


for _app in ALL_APPS:
    _name = _app.replace("-", "_")
    setattr(
        OptionTests,
        "test_version_" + _name,
        lambda self, app=_app: self.check_version(app),
    )
    setattr(
        OptionTests,
        "test_help_" + _name,
        lambda self, app=_app: self.check_help(app),
    )


class AppListTests(unittest.TestCase):
    """Every demo app is in ALL_APPS, so that the tests above run it."""

    def test_every_app_of_the_makefiles_is_listed(self):
        makefiles = sorted((itest.REPO_ROOT / "apps").glob("*/Makefile"))
        if not makefiles:
            self.skipTest("there is no apps directory in %s" % itest.REPO_ROOT)
        known = set(ALL_APPS) | set(NOT_TESTED)
        unlisted = []
        for makefile in makefiles:
            text = makefile.read_text(errors="replace")
            match = re.search(r"^TARGET\s*[:?]?=\s*(\S+)", text, re.MULTILINE)
            if match and match.group(1) not in known:
                unlisted.append(match.group(1))
        self.assertEqual(unlisted, [], "add the apps to ALL_APPS in test_apps.py")


class EnvironmentTests(unittest.TestCase):
    """The apps do not inherit the BACnet settings of the user."""

    def test_inherited_bacnet_settings_are_removed(self):
        inherited = {
            "BACNET_FILE_ALLOWED_DIRS": "/",
            "BACNET_BBMD_ADDRESS": "192.0.2.1",
            "BACNET_BDT_ADDR_1": "192.0.2.2",
            "BACNET_IP_PORT": "47808",
        }
        with mock.patch.dict(os.environ, inherited):
            env = itest.app_environment(45000, BACNET_APDU_TIMEOUT="200")
        for name in ("BACNET_FILE_ALLOWED_DIRS", "BACNET_BBMD_ADDRESS", "BACNET_BDT_ADDR_1"):
            self.assertNotIn(name, env)
        self.assertEqual(env["BACNET_IP_PORT"], "45000")
        self.assertEqual(env["BACNET_IFACE"], itest.loopback_interface())
        self.assertEqual(env["BACNET_APDU_TIMEOUT"], "200")
        self.assertEqual(env.get("PATH"), os.environ.get("PATH"))


class ServiceTests(ServerTestCase):
    """The client apps that call one service of the full demo server each.

    The tests share the server, so a test leaves the server as it found it.
    """

    @needs("bacwh")
    def test_who_has(self):
        result = self.run_app("bacwh", "analog-value", 1, env=SHORT_WAIT)
        self.assert_ok(result, "I-Have: analog-value 1 from device %d" % INSTANCE)

    @needs("bacrr")
    def test_read_range(self):
        result = self.run_app("bacrr", INSTANCE, "trend-log", 1, "log-buffer", 1, 1, 1)
        self.assert_ok(result, "log-buffer")
        result = self.run_app(
            "bacrr", INSTANCE, "analog-value", 1, "present-value", 1, 1, 1
        )
        self.assert_error(result, "property-is-not-a-list")

    @needs("bacgas")
    def test_get_alarm_summary(self):
        # intrinsic reporting is a build option of the demo server
        result = self.run_app("bacgas", INSTANCE)
        self.skip_if_unrecognized(result, "GetAlarmSummary")
        self.assert_ok(result)
        self.assertRegex(result.stdout, r"\d+ active alarm\(s\)", result)

    @needs("bacge")
    def test_get_event_information(self):
        result = self.run_app("bacge", INSTANCE)
        self.skip_if_unrecognized(result, "GetEventInformation")
        self.assert_ok(result, "GetEventInformation")
        # the server has no active events, which is an empty list
        self.assertNotIn("length -1", result.text, result)
        self.assertRegex(result.stdout, r"(?m)^0\s+Total", result)

    @needs("bacdcc")
    def test_device_communication_control(self):
        # an error in the reply does not change the exit code of bacdcc
        refused = self.run_app("bacdcc", INSTANCE, 0)
        self.assertIn("password-failure", refused.text, refused)
        result = self.run_app("bacdcc", INSTANCE, 0, 0, REINIT_PASSWORD)
        self.assert_ok(result, "DeviceCommunicationControl Acknowledged!")

    @needs("bacpt")
    def test_private_transfer(self):
        result = self.run_app("bacpt", INSTANCE, 260, 1, 4, "1.5")
        self.assert_ok(result, "PrivateTransfer:vendorID=260")
        self.assertIn("1.500000", result.stdout, result)

    @needs("bacscov")
    def test_subscribe_cov(self):
        subscription = (INSTANCE, "analog-value", 1, 1)
        result = self.run_app("bacscov", *subscription, "cancel")
        self.assert_ok(result, "SubscribeCOV Acknowledged!")
        # bacscov keeps running to print the notifications. A server built with
        # BAC_ROUTING, which the CMake build does by default, acknowledges the
        # subscription, but handler_cov_task() runs only for routed devices, so
        # it never sends a notification.
        result = self.server.watch(
            "bacscov", *subscription, "unconfirmed", 60, until="Received Notification"
        )
        self.run_app("bacscov", *subscription, "cancel")
        self.assertFalse(result.timed_out, self.describe(result, "no notification"))

    @needs("bacpoll")
    def test_poll_is_a_server_and_a_client(self):
        result = self.server.watch(
            "bacpoll",
            INSTANCE,
            "analog-value",
            1,
            "--print-seconds",
            1,
            until="analog-value-1=",
        )
        self.assertFalse(result.timed_out, self.describe(result, "no value"))

    @needs("bacrbdt")
    def test_read_broadcast_distribution_table(self):
        result = self.run_app("bacrbdt", "127.0.0.1", self.server.port, env=SHORT_WAIT)
        self.assert_ok(result, "BDT-001: 127.0.0.1:%d" % self.server.port)

    @needs("bacrfdt")
    def test_read_foreign_device_table(self):
        result = self.run_app("bacrfdt", "127.0.0.1", self.server.port, env=SHORT_WAIT)
        # the client apps are the foreign devices of the server
        self.assert_ok(result, "FDT-001: 127.0.0.1:%d" % self.server.client_port)

    @needs("bacwbdt")
    def test_write_broadcast_distribution_table(self):
        # the table that the server has already
        table = "127.0.0.1:%d" % self.server.port
        result = self.run_app("bacwbdt", "127.0.0.1", self.server.port, table)
        self.assert_ok(result, "BVLC Result: Successful Completion")

    @needs("bacts")
    def test_time_synchronization(self):
        since = len(self.server.log())
        self.assert_ok(self.run_app("bacts", env=SHORT_WAIT))
        self.assert_logged("Received Local Time", since)
        since = len(self.server.log())
        self.assert_ok(self.run_app("bacts", "--utc", env=SHORT_WAIT))
        self.assert_logged("Received UTC Time", since)

    @needs("bacucov")
    def test_unconfirmed_cov_notification(self):
        since = len(self.server.log())
        result = self.run_app(
            "bacucov", 1, INSTANCE, "analog-input", 1, 0, "present-value", 4, "1.0"
        )
        self.assert_ok(result)
        self.assert_logged("Received Notification", since)

    @needs("bacupt")
    def test_unconfirmed_private_transfer(self):
        since = len(self.server.log())
        self.assert_ok(self.run_app("bacupt", INSTANCE, 260, 1, 4, "1.5"))
        self.assert_logged("Received Unconfirmed Private Transfer", since)

    @needs("bacapdu")
    def test_raw_apdu(self):
        # a ReadProperty request for the object-name of the Device, sent to
        # the server that the Who-Is found, and to the address of the server
        apdu = "0005010c0c02000fa0194d"
        mac = ("--mac", "127.0.0.1:%d" % self.server.port)
        for address in ((), mac):
            with self.subTest(address=address):
                since = len(self.server.log())
                result = self.run_app(
                    "bacapdu", INSTANCE, *address, apdu, env=SHORT_WAIT
                )
                self.assert_ok(result)
                self.assert_logged("RP: Sending Ack!", since)

    def test_mac_address_without_a_network(self):
        """A MAC address alone is a device on the local network."""
        mac = ("--mac", "127.0.0.1:%d" % self.server.port)
        value = ("analog-value", 1, "present-value")
        for app, args, text in (
            ("bacrp", (INSTANCE, "device", INSTANCE, "object-name"), None),
            ("bacwp", (INSTANCE, *value, 16, -1, 4, "1.0"), "Acknowledged"),
            ("bacpt", (INSTANCE, 260, 1, 4, "1.5"), "PrivateTransfer:vendorID=260"),
            ("bacco", (INSTANCE, "analog-value", 98), None),
            ("bacdo", (INSTANCE, ANALOG_VALUE, 98), None),
        ):
            with self.subTest(app=app):
                if itest.missing_apps(BIN_DIR, [app]):
                    self.skipTest("not built in %s: %s" % (BIN_DIR, app))
                result = self.run_app(app, *mac, *args, env=SHORT_WAIT)
                self.assert_ok(result, text)
        with self.subTest(app="bacdcc"):
            if itest.missing_apps(BIN_DIR, ["bacdcc"]):
                self.skipTest("not built in %s: bacdcc" % BIN_DIR)
            result = self.run_app("bacdcc", *mac, INSTANCE, 0, env=SHORT_WAIT)
            self.assertIn("password-failure", result.text, result)

    @needs("bacwg")
    def test_write_group(self):
        # the example in the help of bacwg: the channel, the priority, the value
        values = (3, 0, "100.0", 4, 0, "null", 5, 0, -100, 6, 0, "true", 7, 0, 10)
        result = self.run_app("bacwg", 1, 2, "inhibit", *values)
        self.assert_ok(result, "Send WriteGroup-Request successful!")

    @needs("bacwg")
    def test_write_group_with_an_incomplete_value(self):
        # a value without a channel and a priority used to crash bacwg
        result = self.run_app("bacwg", 1, 16, "inhibit", 1, 0, 4, "1.0")
        self.assertEqual(result.returncode, 1, result)
        self.assertIn("Usage", result.text, result)

    @needs("bacerror")
    def test_error_is_sent_without_a_failure_message(self):
        result = self.run_app("bacerror", 1, 1, 1, 1, env=SHORT_WAIT)
        self.assert_ok(result)
        self.assertNotIn("Failed to send", result.text, result)

    def test_apps_that_send_one_message_and_exit(self):
        """The server has no reply to these, so they must only exit with 0."""
        for app, args in (
            ("baciam", (INSTANCE, 260, 1476, 3)),
            ("bacabort", (1, 1)),
            ("bacwhoami", ()),
            ("bacyouare", (1234, 260, 456, 789, "0F")),
            ("bacyouare", (1234, 260, 456, 789, "0F", "--whois")),
            ("bacwir", (-1,)),
            ("bacwinn", ()),
            ("bacnni", (86, 1)),
            ("baciamr", (86,)),
        ):
            with self.subTest(app=app, args=args):
                if itest.missing_apps(BIN_DIR, [app]):
                    self.skipTest("not built in %s: %s" % (BIN_DIR, app))
                self.assert_ok(self.run_app(app, *args, env=SHORT_WAIT, timeout=10))


class RoutingTests(ServerTestCase):
    """The network layer apps, with a gateway, which routes to virtual networks."""

    app = "bacgateway"

    @needs("bacwir")
    def test_who_is_router_to_network(self):
        result = self.run_app("bacwir", -1, env=SHORT_WAIT)
        self.assert_ok(result, "I-Am Router to Network")

    @needs("bacinitr")
    def test_initialize_routing_table(self):
        address = "127.0.0.1:%d" % self.server.port
        result = self.run_app("bacinitr", address, env=SHORT_WAIT)
        self.assert_ok(result, "Initialize-Routing-Table-Ack")


class LocalToolTests(unittest.TestCase):
    """The apps that do not need a BACnet device."""

    @needs("mstpcrc")
    def test_mstp_crc(self):
        # Known answers, which agree with the CRC algorithms in Annex G of the
        # standard. The lines of mstpcrc end with CR LF.
        header = itest.run_app(BIN_DIR, "mstpcrc", "-8", "05", "03", "01", "0D")
        self.assertEqual(header.returncode, 0, header)
        self.assertEqual(header.stdout.splitlines()[-1], "0xA1 Header CRC", header)
        data = itest.run_app(BIN_DIR, "mstpcrc", "-16", "05", "03", "01", "0D")
        self.assertEqual(data.returncode, 0, data)
        self.assertEqual(
            data.stdout.splitlines()[-2:], ["0xD0 Data CRC", "0xBF Data CRC"], data
        )
        nothing = itest.run_app(BIN_DIR, "mstpcrc")
        self.assertEqual(nothing.returncode, 1, nothing)

    @needs("mstpcrc")
    def test_mstp_crc_writes_a_capture_file(self):
        # -m and -f save the frames to a file for Wireshark
        for args, files in (
            (("-m", "05", "03", "01", "0D"), None),
            (("-f", "capture.txt"), {"capture.txt": "05 03 01 0D\n55 FF 00 01\n"}),
        ):
            with self.subTest(args=args):
                result = itest.run_app(BIN_DIR, "mstpcrc", *args, files=files)
                self.assertEqual(result.returncode, 0, result)
                self.assertIn("saving capture to mstp_", result.stdout, result)

    @needs("mstpcrc")
    def test_mstp_crc_fails_without_a_capture_file(self):
        # mstpcrc used to exit with 0 after it failed to create the file
        if hasattr(os, "geteuid") and os.geteuid() == 0:
            self.skipTest("root can write in a directory that is not writable")
        for args, files in (
            (("-m", "05", "03", "01", "0D"), None),
            (("-f", "capture.txt"), {"capture.txt": "05 03 01 0D\n"}),
        ):
            with self.subTest(args=args):
                result = itest.run_app(
                    BIN_DIR, "mstpcrc", *args, files=files, read_only=True
                )
                self.assertEqual(result.returncode, 1, result)
                self.assertIn("failed to open mstp_", result.stderr, result)

    @needs("mstpcrc")
    def test_mstp_crc_fails_without_a_text_file(self):
        # mstpcrc used to crash for a text file that it could not open
        for args in (("-f", "missing.txt"), ("-f",)):
            with self.subTest(args=args):
                result = itest.run_app(BIN_DIR, "mstpcrc", *args)
                self.assertEqual(result.returncode, 1, result)
                self.assertIn("-f filename", result.stderr, result)

    @needs("bacts")
    def test_time_synchronization_prints_the_time(self):
        result = itest.run_app(BIN_DIR, "bacts", "--now")
        self.assertEqual(result.returncode, 0, result)
        self.assertRegex(result.stdout, r"\d{4}/\d\d/\d\d-\d\d:\d\d:\d\d\.\d\d", result)

    @needs("mstpcap")
    def test_mstp_capture_lists_the_serial_ports(self):
        result = itest.run_app(BIN_DIR, "mstpcap", "--extcap-interfaces")
        self.assertEqual(result.returncode, 0, result)
        # a host without serial ports, such as a container, prints nothing
        lines = result.stdout.splitlines()
        if not lines:
            self.skipTest("the host has no serial ports")
        for line in lines:
            self.assertRegex(line, r"^interface \{value=.+\}\{display=.+\}$", result)

    @needs("mstpcap")
    def test_mstp_capture_extcap_options_print_and_exit(self):
        # Wireshark gives the interface before the option. mstpcap used to take
        # the option as the baud rate of the interface, and to start to capture.
        port = "/dev/ttyS0"
        for option, text in (
            ("--extcap-dlts", "dlt {number="),
            ("--extcap-config", "arg {number=0}{call=--baud}"),
        ):
            with self.subTest(option=option):
                result = itest.run_app(
                    BIN_DIR, "mstpcap", "--extcap-interface", port, option, timeout=3
                )
                self.assertEqual(result.returncode, 0, result)
                self.assertIn(text, result.stdout, result)
        result = itest.run_app(
            BIN_DIR, "mstpcap", "--extcap-dlts", "--extcap-interface", port, timeout=3
        )
        self.assertIn("dlt {number=", result.stdout, result)
        result = itest.run_app(BIN_DIR, "mstpcap", "--extcap-dlts", timeout=3)
        self.assertIn("An interface must be provided", result.stdout, result)


def main():
    global BIN_DIR
    parser = argparse.ArgumentParser(description=__doc__.split("\n")[0], add_help=False)
    parser.add_argument("--bin-dir", help="directory with the built demo apps")
    options, rest = parser.parse_known_args()
    if options.bin_dir:
        BIN_DIR = pathlib.Path(options.bin_dir)
    if sys.platform == "win32" or itest.loopback_interface() is None:
        print("SKIP: the loopback test setup needs Linux, macOS, or BSD")
        return itest.SKIP_EXIT_CODE
    missing = itest.missing_apps(BIN_DIR, ["bacserv"] + list(CLIENT_APPS))
    if missing:
        print("SKIP: not built in %s: %s" % (BIN_DIR, " ".join(missing)))
        print("Build the apps (make) or pass --bin-dir.")
        return itest.SKIP_EXIT_CODE
    program = unittest.main(argv=[sys.argv[0]] + rest, verbosity=2, exit=False)
    return 0 if program.result.wasSuccessful() else 1


if __name__ == "__main__":
    sys.exit(main())
