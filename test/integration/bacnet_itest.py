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


def app_environment(port, **extra):
    """Return the environment of an app, with a loopback datalink on the port.

    The apps read their settings from BACNET_* variables. The ones that the
    user has set are left out, so that an inherited BACNET_FILE_ALLOWED_DIRS
    cannot let a test server write outside its temporary directory, and an
    inherited BBMD or BDT setting cannot connect the apps to a real network.
    """
    env = {k: v for k, v in os.environ.items() if not k.startswith("BACNET_")}
    env["BACNET_IFACE"] = loopback_interface()
    env["BACNET_IP_PORT"] = str(port)
    env.update(extra)
    return env


def run_app(bin_dir, app, *args, timeout=10, files=None, read_only=False):
    """Run an app that needs no server, for example to print its version.

    The app runs in an empty directory, so the files that it writes do not
    stay, and its datalink uses a free loopback UDP port, so it sends nothing
    on a real network. The directory has the files in files, a dict of names
    and text, and it is not writable when read_only is set. Return a Result,
    which has timed_out set when the app did not exit in time.
    """
    args = [str(a) for a in args]
    env = app_environment(free_udp_ports(1)[0])
    program = str(pathlib.Path(bin_dir).resolve() / app)
    with tempfile.TemporaryDirectory(prefix="bacnet-itest-") as workdir:
        for name, text in (files or {}).items():
            (pathlib.Path(workdir) / name).write_text(text)
        if read_only:
            os.chmod(workdir, 0o500)
        try:
            done = subprocess.run(
                [program] + args,
                cwd=workdir,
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
        finally:
            if read_only:
                os.chmod(workdir, 0o700)
    return Result(
        [app] + args, done.returncode, _as_text(done.stdout), _as_text(done.stderr)
    )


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


def _stop_process(process):
    """Stop a process that was started in its own session, and its children."""
    if process.poll() is None:
        try:
            os.killpg(process.pid, signal.SIGTERM)
        except ProcessLookupError:
            pass
        try:
            process.wait(timeout=5)
        except subprocess.TimeoutExpired:
            os.killpg(process.pid, signal.SIGKILL)
            process.wait()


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
        # the apps run in other directories, so the path cannot be relative
        self.bin_dir = pathlib.Path(bin_dir).resolve()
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
        return app_environment(port, **extra)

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

    def _client_env(self, extra=None):
        """Return the environment of a client app, which is a foreign device."""
        values = {
            "BACNET_BBMD_ADDRESS": "127.0.0.1",
            "BACNET_BBMD_PORT": str(self.port),
            "BACNET_BBMD_TIMETOLIVE": str(FDR_TTL_SECONDS),
            "BACNET_APDU_TIMEOUT": str(APDU_TIMEOUT_MS),
        }
        values.update(extra or {})
        return self._env(self.client_port, **values)

    def run(self, app, *args, timeout=30, env=None):
        """Run a client app, registered with the server as a foreign device.

        The env is a dictionary of environment variables for the app, for
        example a shorter BACNET_APDU_TIMEOUT for an app that waits for a reply
        that the server does not send.
        """
        args = [str(a) for a in args]
        try:
            done = subprocess.run(
                [str(self.bin_dir / app)] + args,
                cwd=str(self.client_dir),
                env=self._client_env(env),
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

    def watch(self, app, *args, until, timeout=10):
        """Run a client app that does not exit, until it prints the text.

        The app is stopped when the text shows up, or after the timeout.
        Return a Result with what the app printed, which has timed_out set when
        the text did not show up in time.
        """
        args = [str(a) for a in args]
        path = self.workdir / ("watch-%s.log" % app)
        with open(str(path), "wb") as output:
            process = subprocess.Popen(
                [str(self.bin_dir / app)] + args,
                cwd=str(self.client_dir),
                env=self._client_env(),
                stdin=subprocess.DEVNULL,
                stdout=output,
                stderr=subprocess.STDOUT,
                start_new_session=True,
                preexec_fn=_die_with_parent,
            )
        deadline = time.monotonic() + timeout
        try:
            while True:
                found = until in path.read_text(errors="replace")
                if found or process.poll() is not None or time.monotonic() > deadline:
                    break
                time.sleep(0.1)
        finally:
            _stop_process(process)
        return Result(
            [app] + args,
            process.returncode,
            path.read_text(errors="replace"),
            "",
            timed_out=not found,
        )

    def log(self):
        """Return what the server printed."""
        try:
            return (self.workdir / "server.log").read_text(errors="replace")
        except OSError:
            return ""

    def wait_for_log(self, text, since=0, timeout=5.0):
        """Wait until the server logged the text after the offset.

        The offset is the length of the log before the request that the
        server is expected to log. Return True when the text showed up.
        """
        deadline = time.monotonic() + timeout
        while text not in self.log()[since:]:
            if time.monotonic() > deadline:
                return False
            time.sleep(0.1)
        return True

    def stop(self):
        """Stop the server and the processes that it started."""
        if self.process is not None:
            _stop_process(self.process)
        if self._log is not None:
            self._log.close()
            self._log = None

    def cleanup(self):
        """Stop the server and remove its temporary directory."""
        self.stop()
        if self in _live_servers:
            _live_servers.remove(self)
        shutil.rmtree(str(self.workdir), ignore_errors=True)
