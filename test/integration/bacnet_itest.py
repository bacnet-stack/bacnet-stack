# SPDX-License-Identifier: MIT
"""Run the BACnet Stack demo apps against each other on the loopback interface.

A client and a server on one host cannot share UDP port 47808, and BACnet/IP
broadcasts do not work on the loopback interface. Instead, each server
listens on its own UDP port and acts as the BBMD, and each client registers
with it as a foreign device (Foreign Device Registration) from its own UDP
port. The BBMD then forwards the client's Who-Is and the server's I-Am as
unicast. No root privileges, namespaces, or extra network interfaces are
needed, and nothing is sent on a real network.

Only the Python standard library is used.
"""
import atexit
import os
import pathlib
import platform
import shutil
import signal
import socket
import subprocess
import tempfile
import time

# the exit code that CTest treats as "skipped" (SKIP_RETURN_CODE)
SKIP_EXIT_CODE = 77
DEVICE_INSTANCE = 4000
# the foreign device registration time-to-live of the client apps, seconds
FDR_TTL_SECONDS = 60
# the APDU timeout of the client apps, milliseconds. The default of 3000 makes
# apps that wait for unconfirmed responses, like bacwi, take 9 seconds.
APDU_TIMEOUT_MS = 1000
REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]

_live_servers = []


def loopback_interface():
    """Return the loopback interface name used by the demo apps, or None."""
    system = platform.system()
    if system == "Linux":
        return "lo"
    if system in ("Darwin", "FreeBSD", "OpenBSD", "NetBSD"):
        return "lo0"
    return None


def default_bin_dir():
    """Return the directory with the built demo apps.

    It is BACNET_APPS_BIN_DIR when set, otherwise <repo>/bin, which is where
    the top level Makefile puts the apps. A CMake build keeps the apps in
    its build directory.
    """
    value = os.environ.get("BACNET_APPS_BIN_DIR")
    if value:
        return pathlib.Path(value)
    return REPO_ROOT / "bin"


def missing_apps(bin_dir, names):
    """Return the names from the list that are not executable in bin_dir."""
    return [
        name
        for name in names
        if not os.access(str(pathlib.Path(bin_dir) / name), os.X_OK)
    ]


def free_udp_ports(count):
    """Return count distinct UDP ports on 127.0.0.1 that are free right now."""
    sockets = []
    try:
        for _ in range(count):
            sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
            sock.bind(("127.0.0.1", 0))
            sockets.append(sock)
        return [sock.getsockname()[1] for sock in sockets]
    finally:
        for sock in sockets:
            sock.close()


def _as_text(value):
    if value is None:
        return ""
    if isinstance(value, bytes):
        return value.decode(errors="replace")
    return value


def _die_with_parent():
    """Make a child process exit when this process dies (Linux only)."""
    try:
        import ctypes

        libc = ctypes.CDLL(None)
        libc.prctl(1, signal.SIGTERM)  # PR_SET_PDEATHSIG
    except (OSError, AttributeError):
        pass


def _stop_live_servers():
    for server in list(_live_servers):
        server.cleanup()


atexit.register(_stop_live_servers)


class Result:
    """The outcome of one client app run."""

    def __init__(self, args, returncode, stdout, stderr, timed_out=False):
        self.args = args
        self.returncode = returncode
        self.stdout = stdout
        self.stderr = stderr
        self.timed_out = timed_out

    @property
    def text(self):
        """The standard output followed by the standard error."""
        return self.stdout + self.stderr

    def __str__(self):
        state = "TIMED OUT" if self.timed_out else "rc=%d" % self.returncode
        return "$ %s\n[%s]\n%s" % (" ".join(self.args), state, self.text.rstrip())


class Server:
    """A demo server on loopback that is also the BBMD for the demo clients.

    The server runs in its own temporary directory, which holds a "files"
    directory for the File objects. The same object runs client apps that
    are registered with it as a foreign device.
    """

    def __init__(
        self,
        bin_dir,
        app="bacserv",
        instance=DEVICE_INSTANCE,
        name="ITestServer",
        files=None,
    ):
        self.bin_dir = pathlib.Path(bin_dir)
        self.app = app
        self.instance = instance
        self.name = name
        self.workdir = pathlib.Path(tempfile.mkdtemp(prefix="bacnet-itest-"))
        self.server_dir = self.workdir / "server"
        self.client_dir = self.workdir / "client"
        (self.server_dir / "files").mkdir(parents=True)
        self.client_dir.mkdir()
        for relative, content in (files or {}).items():
            path = self.server_dir / relative
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_bytes(content)
        self.port, self.client_port = free_udp_ports(2)
        self.process = None
        self._log = None

    def _env(self, port, **extra):
        env = dict(os.environ)
        env["BACNET_IFACE"] = loopback_interface()
        env["BACNET_IP_PORT"] = str(port)
        env.update(extra)
        return env

    def start(self):
        """Start the server and wait until a client can find it."""
        self._log = open(str(self.workdir / "server.log"), "wb")
        self.process = subprocess.Popen(
            [str(self.bin_dir / self.app), str(self.instance), self.name],
            cwd=str(self.server_dir),
            env=self._env(self.port),
            stdout=self._log,
            stderr=subprocess.STDOUT,
            start_new_session=True,
            preexec_fn=_die_with_parent,
        )
        _live_servers.append(self)
        self.wait_ready()

    def wait_ready(self, timeout=20.0):
        """Wait until a client can read the server through the BBMD."""
        deadline = time.monotonic() + timeout
        while True:
            if self.process.poll() is not None:
                raise RuntimeError(
                    "%s exited early (rc=%s):\n%s"
                    % (self.app, self.process.returncode, self.log())
                )
            result = self.run(
                "bacrp",
                self.instance,
                "device",
                self.instance,
                "object-identifier",
                timeout=5,
            )
            if "device, %d" % self.instance in result.stdout:
                return
            if time.monotonic() > deadline:
                raise RuntimeError(
                    "%s was not reachable in %.0f seconds:\n%s\n%s"
                    % (self.app, timeout, result, self.log())
                )
            time.sleep(0.3)

    def run(self, app, *args, timeout=30):
        """Run a client app, registered with the server as a foreign device."""
        args = [str(a) for a in args]
        env = self._env(
            self.client_port,
            BACNET_BBMD_ADDRESS="127.0.0.1",
            BACNET_BBMD_PORT=str(self.port),
            BACNET_BBMD_TIMETOLIVE=str(FDR_TTL_SECONDS),
            BACNET_APDU_TIMEOUT=str(APDU_TIMEOUT_MS),
        )
        try:
            done = subprocess.run(
                [str(self.bin_dir / app)] + args,
                cwd=str(self.client_dir),
                env=env,
                stdin=subprocess.DEVNULL,
                stdout=subprocess.PIPE,
                stderr=subprocess.PIPE,
                timeout=timeout,
            )
        except subprocess.TimeoutExpired as error:
            return Result(
                [app] + args,
                -1,
                _as_text(error.stdout),
                _as_text(error.stderr),
                timed_out=True,
            )
        return Result(
            [app] + args,
            done.returncode,
            _as_text(done.stdout),
            _as_text(done.stderr),
        )

    def log(self):
        """Return what the server printed."""
        try:
            return (self.workdir / "server.log").read_text(errors="replace")
        except OSError:
            return ""

    def stop(self):
        """Stop the server and the processes that it started."""
        process = self.process
        if process is not None and process.poll() is None:
            try:
                os.killpg(process.pid, signal.SIGTERM)
            except ProcessLookupError:
                pass
            try:
                process.wait(timeout=5)
            except subprocess.TimeoutExpired:
                os.killpg(process.pid, signal.SIGKILL)
                process.wait()
        if self._log is not None:
            self._log.close()
            self._log = None

    def cleanup(self):
        """Stop the server and remove its temporary directory."""
        self.stop()
        if self in _live_servers:
            _live_servers.remove(self)
        shutil.rmtree(str(self.workdir), ignore_errors=True)
