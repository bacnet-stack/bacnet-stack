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
import pathlib
import sys
import time
import unittest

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

SERVER_APPS = ("bacserv", "bacbasic", "bacmini", "bacgateway", "bacgateway2")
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
BACKUP_FILE_CONTENT = b"HELLO-BACKUP-FILE\n"
SECRET_FILE_CONTENT = b"TOP-SECRET\n"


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
