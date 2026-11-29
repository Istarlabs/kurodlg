#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 Pascal Klose
# SPDX-License-Identifier: GPL-3.0-or-later
"""Starts every mode of the built kurodlg once, offscreen, and says which one does not come up.

    python3 Scripts/smoke.py                  the binary of `cpp.py build` (build/bin/kurodlg)
    python3 Scripts/smoke.py --binary PATH    another one, e.g. /usr/bin/kurodlg to compare with the package

What the unit tests cannot see: that the QML module registers its types, that each window loads, that the progress
dialog claims its bus name and answers on it. A window mode passes when it is still running after a moment - it
waits for the user then; one that exits has failed to show its window. `--progress` is driven over D-Bus to its
end. Afterwards the journal is read for QML errors of kurodlg's own windows - Qt logs them there, not on stderr, on
this machine.

Not started: `--passivepopup`, which would put a real notification on the desktop at every run.

Needs a session bus and `dbus-send`; the journal check needs `journalctl` and is skipped without it. Exits 1 when
a mode failed.
"""
import argparse
import os
import shutil
import subprocess
import sys
import tempfile
import time
from pathlib import Path

PROJECT = Path(__file__).resolve().parent.parent
DEFAULT_BINARY = PROJECT / "build" / "bin" / "kurodlg"

# How long a window mode gets to come up, and how long the progress launcher may take to print its handle.
SETTLE_SECONDS = 2.0
LAUNCH_TIMEOUT_SECONDS = 20

INTERFACE = "net.kurokyuu.kurodlg.ProgressDialog"

# A form file with one profile, so --file needs no --profile.
FORMS_TOML = """form = "Smoke test"
[[field]]
name = "name"
type = "text"
[[field]]
name = "mode"
type = "combo"
choices = ["fast", "slow"]
"""

# Logged by kirigami-addons' own About page code in every kurodlg version; nothing kurodlg does causes it.
KNOWN_FOREIGN = ("kirigamiaddons/components/MessageDialog.qml",)
OWN_QML = "qt/qml/net/kurokyuu/kurodlg/"


def environment():
    env = dict(os.environ)
    env["QT_QPA_PLATFORM"] = "offscreen"
    # Its own messages in English, whatever the desktop runs in.
    env["LANGUAGE"] = "en"
    return env


def window_mode(binary, arguments, stdin=None):
    """Passes when the process is still running after SETTLE_SECONDS; it is stopped then."""
    process = subprocess.Popen([str(binary), *arguments], env=environment(), stdin=subprocess.PIPE,
                               stdout=subprocess.DEVNULL, stderr=subprocess.PIPE, text=True)

    if stdin is not None:
        process.stdin.write(stdin)
    process.stdin.close()

    time.sleep(SETTLE_SECONDS)

    if process.poll() is not None:
        return False, f"exited with {process.returncode}: {process.stderr.read().strip()}"

    process.terminate()
    process.wait(timeout=5)
    return True, "window came up"


def dbus(service, *arguments):
    return subprocess.run(["dbus-send", "--session", "--print-reply", f"--dest={service}", "/ProgressDialog",
                           *arguments], capture_output=True, text=True)


def progress_mode(binary):
    """The launcher prints `<service> <path>`; the dialog then takes a value, answers wasCancelled and closes."""
    try:
        launcher = subprocess.run([str(binary), "--progress", "Smoke test", "10"], env=environment(),
                                  capture_output=True, text=True, timeout=LAUNCH_TIMEOUT_SECONDS)
    except subprocess.TimeoutExpired:
        return False, "the launcher printed no handle"

    if launcher.returncode != 0:
        return False, f"launcher exited with {launcher.returncode}: {launcher.stderr.strip()}"

    service, _, path = launcher.stdout.strip().partition(" ")

    if path != "/ProgressDialog":
        return False, f"unexpected handle {launcher.stdout.strip()!r}"

    steps = [
        ("value", dbus(service, "org.freedesktop.DBus.Properties.Set", f"string:{INTERFACE}", "string:value",
                       "variant:int32:5")),
        ("wasCancelled", dbus(service, f"{INTERFACE}.wasCancelled")),
        ("close", dbus(service, f"{INTERFACE}.close")),
    ]

    for name, result in steps:
        if result.returncode != 0:
            return False, f"{name} over D-Bus failed: {result.stderr.strip()}"

    return True, f"{service}: value, wasCancelled, close"


def journal_errors(since):
    """kurodlg's own QML errors since `since`; None when the journal cannot be read."""
    if shutil.which("journalctl") is None:
        return None

    result = subprocess.run(["journalctl", "--quiet", "--no-pager", "-o", "cat", f"--since=@{int(since)}",
                             "_COMM=kurodlg"], capture_output=True, text=True)

    if result.returncode != 0:
        return None

    return [line for line in result.stdout.splitlines()
            if OWN_QML in line and not any(foreign in line for foreign in KNOWN_FOREIGN)]


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--binary", type=Path, default=DEFAULT_BINARY, help="the kurodlg to start")
    arguments = parser.parse_args()

    if not arguments.binary.is_file():
        sys.exit(f"refused: no {arguments.binary} - build it first: python3 Scripts/cpp.py build")

    if shutil.which("dbus-send") is None:
        sys.exit("refused: dbus-send is missing, and --progress cannot be checked without it")

    started = time.time() - 1
    failures = 0

    with tempfile.TemporaryDirectory(prefix="kurodlg-smoke-") as directory:
        forms = Path(directory) / "forms.toml"
        forms.write_text(FORMS_TOML, encoding="utf-8")

        checks = [
            ("--form", lambda: window_mode(arguments.binary, ["--form", "Smoke test", "--field", "a:text:A"])),
            ("--file", lambda: window_mode(arguments.binary, ["--file", str(forms)])),
            ("--configure", lambda: window_mode(arguments.binary, ["--file", str(forms), "--configure"])),
            ("--textbox", lambda: window_mode(arguments.binary, ["--textbox", "Smoke test"], stdin="a line\n")),
            ("--about", lambda: window_mode(arguments.binary, ["--about"])),
            ("--progress", lambda: progress_mode(arguments.binary)),
        ]

        for name, check in checks:
            passed, detail = check()
            failures += not passed
            print(f"  {'ok  ' if passed else 'FAIL'}  {name:<12} {detail}")

    errors = journal_errors(started)

    if errors is None:
        print("  skip  journal      not readable here")
    elif errors:
        failures += 1
        print(f"  FAIL  journal      {len(errors)} QML error(s) of kurodlg's own:")
        for line in errors:
            print(f"          {line}")
    else:
        print("  ok    journal      no QML errors of kurodlg's own")

    print(f"\n{'all modes came up' if failures == 0 else f'{failures} check(s) failed'}")
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
