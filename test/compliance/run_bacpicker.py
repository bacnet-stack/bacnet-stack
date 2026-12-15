#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Run BACpicker, an ANSI/ASHRAE 135.1 conformance test tool, against bacserv.

BACpicker (https://github.com/bacnet-stack/bacpicker) is a Python tool that
is built on BACpypes3. It discovers a BACnet server, the IUT, and runs the
135.1 tests that apply to it. This script starts the bacserv demo server on
the loopback interface and sends the BACpicker requests directly to it, so
it needs no broadcast, root privileges, or network access. BACpicker reads
the server and writes an EPICS for it first, so that the tests that need an
EPICS run too. Use --epics to give an EPICS of your own.

bacserv does not pass every test. The tests that are known to fail are in
known-failures.json. The run fails when
  - a test fails or has an error that is not in that file, a regression, or
  - a test in that file passes now, so that the file stays accurate.
Use --update-baseline to write the file from the current results.

BACpicker needs Python 3.9 or later and BACpypes3. It is not part of the
standard library, so the run is skipped (exit code 77) when it is not found
in --bacpicker, $BACPICKER, --venv, or PATH. To install it in a virtual
environment, add --venv DIR --install (this needs network access):

    python3 run_bacpicker.py --bin-dir /path/to/apps --venv .venv --install
"""
import argparse
import json
import os
import pathlib
import re
import shutil
import subprocess
import sys

HERE = pathlib.Path(__file__).resolve().parent
# the loopback server helpers are shared with the integration tests
sys.path.insert(0, str(HERE.parent / "integration"))
import bacnet_itest as itest  # noqa: E402

REQUIREMENTS = HERE / "requirements.txt"
BASELINE = HERE / "known-failures.json"
INSTANCE = itest.DEVICE_INSTANCE
BACKUP_FILE_CONTENT = b"HELLO-BACKUP-FILE\n"
FAILED = ("FAIL", "ERROR")
# the reports that BACpicker writes in the report directory in every run
REPORT_FILES = ("report.json", "report.junit.xml", "report.epics")


def clause_key(clause):
    """Sort 9.2.1 before 9.10.1, and 5(a) before 5(b)."""
    return [int(p) if p.isdigit() else p for p in re.findall(r"\d+|\D+", clause)]


def find_bacpicker(path, venv):
    """Return the bacpicker command to run, or None."""
    candidates = [path, os.environ.get("BACPICKER")]
    if venv:
        candidates.append(str(pathlib.Path(venv) / "bin" / "bacpicker"))
    candidates.append(shutil.which("bacpicker"))
    for candidate in candidates:
        if candidate and os.access(candidate, os.X_OK):
            return candidate
    return None


def install_bacpicker(venv):
    """Create the virtual environment and install the pinned BACpicker."""
    venv = pathlib.Path(venv)
    if not (venv / "bin" / "bacpicker").exists():
        import venv as venv_module

        venv_module.EnvBuilder(with_pip=True).create(str(venv))
        subprocess.run(
            [str(venv / "bin" / "python"), "-m", "pip", "install", "--quiet"]
            + ["-r", str(REQUIREMENTS)],
            check=True,
        )


def connection_args(command, server, tester_port):
    """Return the BACpicker command line that selects the server.

    BACpicker sends its requests directly to the server, and registers with
    the server as a foreign device so that it also receives the broadcasts
    that the server sends, such as the I-Have.
    """
    return [
        command,
        "-a",
        "127.0.0.1/8:%d" % tester_port,
        "-d",
        str(server.instance),
        "-t",
        "127.0.0.1:%d" % server.port,
        "--unicast",
        "--bbmd",
        "127.0.0.1:%d" % server.port,
    ]


def generate_epics(connection, report_dir, timeout):
    """Let BACpicker read the server and write an EPICS for it.

    The EPICS lists the BIBBs that the server appears to support. The tests of
    clause 5 that check the BIBBs need it. Return the path of the EPICS, or
    None when BACpicker did not write it.
    """
    path = report_dir / "iut.tpi"
    # the EPICS of an earlier run must not pass for the one of this run
    try:
        path.unlink()
    except FileNotFoundError:
        pass
    with open(str(report_dir / "bacpicker-epics.log"), "wb") as log:
        try:
            code = subprocess.run(
                connection + ["--generate-epics", str(path)],
                stdout=log,
                stderr=subprocess.STDOUT,
                timeout=timeout,
            ).returncode
        except subprocess.TimeoutExpired:
            return None
    return path if code == 0 and path.exists() else None


def run_bacpicker(connection, epics, report_dir, writes, timeout, extra):
    """Run the tests with the EPICS. Return the exit code of BACpicker."""
    args = connection + [
        "--epics",
        str(epics),
        "-r",
        "console",
        "-r",
        "json",
        "-r",
        "junit",
        "-r",
        "epics",
        "-o",
        str(report_dir),
    ]
    if writes:
        args.append("--allow-writes")
    args.extend(extra)
    with open(str(report_dir / "bacpicker.log"), "wb") as log:
        try:
            return subprocess.run(
                args, stdout=log, stderr=subprocess.STDOUT, timeout=timeout
            ).returncode
        except subprocess.TimeoutExpired:
            return None


def remove_old_reports(report_dir):
    """Remove the reports that an earlier run left in the report directory.

    BACpicker can exit before it writes a report. The reports of the earlier
    run must not pass for the results of this run.
    """
    for name in REPORT_FILES:
        try:
            (report_dir / name).unlink()
        except FileNotFoundError:
            pass


def load_results(report_dir):
    """Return the BACpicker version and the result of each test by clause."""
    with open(str(report_dir / "report.json")) as report_file:
        report = json.load(report_file)
    return report.get("tool_version"), {r["clause"]: r for r in report["results"]}


def first_defect(result):
    for defect in result.get("defects", []):
        return (defect.get("message") or "").replace("\n", " ")[:100]
    return (result.get("reason") or "").replace("\n", " ")[:100]


def write_baseline(path, version, results):
    """Write the tests that fail or have an error as the known failures."""
    known = {c: r["title"] for c, r in results.items() if r["status"] in FAILED}
    data = {"bacpicker": version, "iut": "bacserv", "known_failures": known}
    with open(str(path), "w") as baseline_file:
        json.dump(data, baseline_file, indent=2)
        baseline_file.write("\n")
    return len(known)


def check_results(version, results, baseline, baseline_name):
    """Compare the results with the known failures and print the findings.

    Return 0 when no test fails that is not known to fail, and every known
    failure still fails or is skipped. Otherwise return 1.
    """
    known = baseline["known_failures"]
    counts = {}
    for result in results.values():
        counts[result["status"]] = counts.get(result["status"], 0) + 1
    print(
        "BACpicker %s, %d tests: %s"
        % (
            version,
            len(results),
            " ".join("%s=%d" % (k, counts[k]) for k in sorted(counts)),
        )
    )
    if baseline.get("bacpicker") != version:
        print("note: the baseline is from BACpicker %s" % baseline.get("bacpicker"))
    regressions = sorted(
        (c for c, r in results.items() if r["status"] in FAILED and c not in known),
        key=clause_key,
    )
    fixed = sorted(
        (c for c in known if results.get(c, {}).get("status") == "PASS"),
        key=clause_key,
    )
    for clause in regressions:
        result = results[clause]
        print(
            "REGRESSION %s %s %s: %s"
            % (clause, result["status"], result["title"], first_defect(result))
        )
    for clause in fixed:
        print("FIXED      %s %s: remove it from %s" % (clause, known[clause], baseline_name))
    if regressions or fixed:
        return 1
    print("OK: %d known failures, no regressions" % len(known))
    return 0


def main():
    parser = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    parser.add_argument("--bin-dir", default=str(itest.default_bin_dir()))
    parser.add_argument("--bacpicker", help="the bacpicker command")
    parser.add_argument("--venv", help="virtual environment with bacpicker")
    parser.add_argument(
        "--install", action="store_true", help="install bacpicker into --venv"
    )
    parser.add_argument("--baseline", default=str(BASELINE))
    parser.add_argument(
        "--epics",
        help="use this EPICS, and do not generate one from the server",
    )
    parser.add_argument(
        "--update-baseline",
        action="store_true",
        help="write the known failures from this run",
    )
    parser.add_argument("--no-writes", action="store_true", help="skip tests that write")
    parser.add_argument(
        "--report-dir",
        default="bacpicker-reports",
        help="where the BACpicker reports go (default: %(default)s)",
    )
    parser.add_argument("--timeout", type=int, default=900, help="seconds")
    parser.add_argument(
        "bacpicker_args",
        nargs="*",
        help="after --, more arguments for bacpicker, for example -i '9.32.*'",
    )
    options = parser.parse_args()

    if itest.loopback_interface() is None or sys.platform == "win32":
        print("SKIP: the loopback test setup needs Linux, macOS, or BSD")
        return itest.SKIP_EXIT_CODE
    if options.install:
        if not options.venv:
            parser.error("--install needs --venv")
        install_bacpicker(options.venv)
    command = find_bacpicker(options.bacpicker, options.venv)
    if command is None:
        print("SKIP: bacpicker was not found. Install it with")
        print("  python3 %s --venv DIR --install" % pathlib.Path(__file__).name)
        return itest.SKIP_EXIT_CODE
    missing = itest.missing_apps(options.bin_dir, ["bacserv", "bacrp"])
    if missing:
        print("SKIP: not built in %s: %s" % (options.bin_dir, " ".join(missing)))
        return itest.SKIP_EXIT_CODE

    report_dir = pathlib.Path(options.report_dir).resolve()
    report_dir.mkdir(parents=True, exist_ok=True)
    remove_old_reports(report_dir)
    server = itest.Server(
        options.bin_dir,
        name="ComplianceIUT",
        files={"files/backup_1.bin": BACKUP_FILE_CONTENT},
    )
    try:
        server.start()
        tester_port = itest.free_udp_ports(1)[0]
        connection = connection_args(command, server, tester_port)
        epics = options.epics
        if epics is None:
            epics = generate_epics(connection, report_dir, options.timeout)
        if epics is None:
            print("FAIL: bacpicker did not write an EPICS (see %s)" % report_dir)
            return 1
        code = run_bacpicker(
            connection,
            epics,
            report_dir,
            not options.no_writes,
            options.timeout,
            options.bacpicker_args,
        )
    finally:
        server.cleanup()
    if code is None:
        print("FAIL: bacpicker did not finish in %d seconds" % options.timeout)
        return 1
    if code == 2:
        print("FAIL: bacpicker did not find the server (see %s)" % report_dir)
        return 1
    if not (report_dir / "report.json").exists():
        print("FAIL: bacpicker did not write a report (see %s)" % report_dir)
        return 1
    version, results = load_results(report_dir)
    if options.update_baseline:
        count = write_baseline(options.baseline, version, results)
        print("wrote %d known failures to %s" % (count, options.baseline))
        return 0
    with open(options.baseline) as baseline_file:
        baseline = json.load(baseline_file)
    code = check_results(version, results, baseline, options.baseline)
    print("reports: %s" % report_dir)
    return code


if __name__ == "__main__":
    sys.exit(main())
