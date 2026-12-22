#!/usr/bin/env python3
# SPDX-FileCopyrightText: none
# SPDX-License-Identifier: CC0-1.0
"""Start the installed program, open each workspace and take screenshots.

Needs a session bus. The exit status is 1 if the program crashes or does not react.
"""

import os
import re
import subprocess
import sys
import time
from pathlib import Path

WORKSPACES = ["edit", "color", "audio", "export"]
SIZES = {"desktop": "1920x1080", "laptop": "1366x768"}
START_TIMEOUT = 180

shots = Path("screenshots")
shots.mkdir(exist_ok=True)


def gdbus(destination, path, method, *arguments):
    result = subprocess.run(
        ["gdbus", "call", "--session", "--timeout", "60", "--dest", destination, "--object-path", path, "--method", method, *arguments],
        capture_output=True, text=True,
    )
    return result.stdout if result.returncode == 0 else ""


def main_window():
    names = gdbus("org.freedesktop.DBus", "/org/freedesktop/DBus", "org.freedesktop.DBus.ListNames")
    match = re.search(r"'(org\.kde\.kdenlive[^']*)'", names)
    if match and gdbus(match[1], "/kdenlive/MainWindow_1", "org.kde.KMainWindow.actions"):
        return match[1]
    return None


def screenshot(name, display):
    subprocess.run(["import", "-display", display, "-window", "root", str(shots / f"{name}.png")], check=False)


def try_size(number, label, size):
    display = f":{number}"
    home = Path(f"/tmp/try-{label}")
    home.mkdir(exist_ok=True)
    environment = dict(os.environ, DISPLAY=display, HOME=str(home), QT_QPA_PLATFORM="xcb", LIBGL_ALWAYS_SOFTWARE="1", DEBUGINFOD_URLS="")
    server = subprocess.Popen(["Xvfb", display, "-screen", "0", f"{size}x24"])
    manager = None
    log = Path(f"start-{label}.log")
    problems = []
    try:
        time.sleep(3)
        manager = subprocess.Popen(["openbox"], env=environment)
        with log.open("w") as output:
            program = subprocess.Popen(
                ["gdb", "-batch", "-ex", "set print thread-events off", "-ex", "run", "-ex", "bt 40", "--args", "kdenlive", "--no-welcome"],
                env=environment, stdout=output, stderr=subprocess.STDOUT,
            )
        service = None
        deadline = time.time() + START_TIMEOUT
        while service is None and program.poll() is None and time.time() < deadline:
            time.sleep(2)
            service = main_window()
        time.sleep(10)
        screenshot(f"{label}-start", display)
        if service is None:
            problems.append("the main window did not appear")
        else:
            for workspace in WORKSPACES:
                gdbus(service, "/kdenlive/MainWindow_1", "org.kde.KMainWindow.activateAction", f"workspace_{workspace}")
                time.sleep(4)
                screenshot(f"{label}-{workspace}", display)
                if program.poll() is not None or main_window() is None:
                    problems.append(f"no answer after opening the workspace {workspace}")
                    break
        if program.poll() is None:
            # Close like a user does, to notice crashes on exit
            if service is None:
                subprocess.run(["pkill", "-TERM", "-x", "kdenlive"], check=False)
            else:
                gdbus(service, "/kdenlive/MainWindow_1", "org.kde.KMainWindow.activateAction", "file_quit")
            try:
                program.wait(60)
            except subprocess.TimeoutExpired:
                problems.append("the program did not close")
                screenshot(f"{label}-close", display)
                subprocess.run(["pkill", "-KILL", "-x", "kdenlive"], check=False)
                program.wait(30)
    finally:
        if manager:
            manager.kill()
        server.kill()
    text = log.read_text(errors="replace")
    if "exited normally" not in text:
        problems.append("the program did not exit normally")
    with log.open("a") as output:
        for problem in problems:
            line = f"PROBLEM: {label} {size}: {problem}"
            print(line)
            output.write(line + "\n")
    print(f"{label} {size}: {'failed' if problems else 'passed'}")
    return not problems


results = [try_size(90 + index, label, size) for index, (label, size) in enumerate(SIZES.items())]
sys.exit(0 if all(results) else 1)
