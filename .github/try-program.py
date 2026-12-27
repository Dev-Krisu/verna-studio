#!/usr/bin/env python3
# SPDX-FileCopyrightText: none
# SPDX-License-Identifier: CC0-1.0
"""Start the installed program, build a small project, open each workspace and take screenshots.

Needs a session bus. The exit status is 1 if the program crashes or does not react.
"""

import gettext
import os
import re
import subprocess
import sys
import time
from pathlib import Path

WORKSPACES = ["edit", "color", "audio", "export"]
SIZES = {"desktop": "1920x1080", "laptop": "1366x768"}
START_TIMEOUT = 180
WINDOW_PATH = "/verna/MainWindow_1"

shots = Path("screenshots")


def gdbus(destination, path, method, *arguments):
    result = subprocess.run(
        ["gdbus", "call", "--session", "--timeout", "60", "--dest", destination, "--object-path", path, "--method", method, *arguments],
        capture_output=True, text=True,
    )
    if result.returncode != 0 and "ServiceUnknown" not in result.stderr:
        print("gdbus", method, *arguments, result.stderr.strip())
    return result.stdout if result.returncode == 0 else ""


def main_window():
    names = gdbus("org.freedesktop.DBus", "/org/freedesktop/DBus", "org.freedesktop.DBus.ListNames")
    for service in re.findall(r"'(org\.verna\.verna(?:-\d+|\.kdbus-[\w_]+)?)'", names):
        if gdbus(service, WINDOW_PATH, "org.kde.KMainWindow.actions"):
            return service
    return None


def make_media():
    """Write one file of each kind of clip, with the profile of new projects."""
    folder = Path("/tmp/media")
    folder.mkdir(exist_ok=True)
    files = {
        "Beach.mp4": ["-f", "lavfi", "-i", "testsrc2=s=1920x1080:r=25:d=8", "-f", "lavfi", "-i", "sine=f=330:d=8,tremolo=f=2:d=0.8",
                      "-c:v", "libx264", "-preset", "ultrafast", "-pix_fmt", "yuv420p", "-c:a", "aac", "-shortest"],
        "Interview.mp4": ["-f", "lavfi", "-i", "mandelbrot=s=1920x1080:r=25", "-f", "lavfi", "-i", "anoisesrc=a=0.3:d=6,tremolo=f=1:d=0.9",
                          "-t", "6", "-c:v", "libx264", "-preset", "ultrafast", "-pix_fmt", "yuv420p", "-c:a", "aac"],
        "Logo.png": ["-f", "lavfi", "-i", "gradients=s=1920x1080:c0=orange:c1=teal", "-frames:v", "1"],
        "Music.wav": ["-f", "lavfi", "-i", "sine=f=220:d=15,tremolo=f=3:d=0.7"],
    }
    for name, arguments in files.items():
        subprocess.run(["ffmpeg", "-y", "-loglevel", "error", *arguments, str(folder / name)], check=True)
    title = folder / "Title.kdenlivetitle"
    title.write_text("""<kdenlivetitle duration="125" LC_NUMERIC="C" width="1920" height="1080" out="124">
 <item type="QGraphicsTextItem" z-index="0">
  <position x="560" y="440"><transform>1,0,0,0,1,0,0,0,1</transform></position>
  <content font="DejaVu Sans" font-pixel-size="140" font-weight="700" font-color="255,255,255,255">My first film</content>
 </item>
 <startviewport rect="0,0,1920,1080"/><endviewport rect="0,0,1920,1080"/><background color="0,0,0,0"/>
</kdenlivetitle>
""")
    return [str(folder / name) for name in ("Title.kdenlivetitle", "Music.wav", "Logo.png", "Interview.mp4", "Beach.mp4")]


def fill_timeline(service, media):
    """Each clip is inserted at the start of the timeline, before the previous ones."""
    path = WINDOW_PATH
    description = subprocess.run(["gdbus", "introspect", "--session", "--dest", service, "--object-path", path], capture_output=True, text=True).stdout
    interface = None
    for line in description.splitlines():
        match = re.match(r"\s*interface (\S+) \{", line)
        if match:
            interface = match[1]
        elif "addTimelineClip(" in line:
            break
    else:
        return "the methods to add clips are missing"
    for file in media:
        gdbus(service, path, f"{interface}.addProjectClip", file)
    time.sleep(12)
    for file in media:
        gdbus(service, path, f"{interface}.addTimelineClip", file)
        time.sleep(3)
    activate(service, "zoom_fit")
    time.sleep(4)
    return None


def activate(service, action):
    gdbus(service, WINDOW_PATH, "org.kde.KMainWindow.activateAction", action)


def screenshot(name, display):
    subprocess.run(["import", "-display", display, "-window", "root", str(shots / f"{name}.png")], check=False)


def monitor_options(size):
    """Some versions of Xvfb announce a monitor of 1280x1024, whatever the size of the screen is."""
    usage = subprocess.run(["Xvfb", "-help"], capture_output=True, text=True)
    return ["-crtcs", f"1@{size}"] if "-crtcs" in usage.stdout + usage.stderr else []


def check_window(size, environment):
    """The window has to fill the screen on the first start."""
    result = subprocess.run(["xdotool", "search", "--onlyvisible", "--class", "verna", "getwindowgeometry", "%@"],
                            env=environment, capture_output=True, text=True)
    sizes = [tuple(map(int, found)) for found in re.findall(r"Geometry: (\d+)x(\d+)", result.stdout)]
    width, height = map(int, size.split("x"))
    if any(width - 10 <= w <= width and height - 40 <= h <= height for w, h in sizes):
        return None
    return f"the window does not fill the screen: {sizes} {result.stderr.strip()}"


def try_size(number, label, size, media):
    display = f":{number}"
    home = Path(f"/tmp/try-{label}")
    home.mkdir(exist_ok=True)
    environment = dict(os.environ, DISPLAY=display, HOME=str(home), QT_QPA_PLATFORM="xcb", LIBGL_ALWAYS_SOFTWARE="1", DEBUGINFOD_URLS="")
    server = subprocess.Popen(["Xvfb", display, "-screen", "0", f"{size}x24", *monitor_options(size)])
    manager = None
    log = Path(f"start-{label}.log")
    problems = []
    try:
        time.sleep(3)
        manager = subprocess.Popen(["openbox"], env=environment)
        with log.open("w") as output:
            program = subprocess.Popen(
                ["gdb", "-batch", "-ex", "set print thread-events off", "-ex", "run", "-ex", "bt 40", "--args", "verna", "--no-welcome"],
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
            for problem in (check_window(size, environment), fill_timeline(service, media)):
                if problem:
                    problems.append(problem)
            # Play from the start, to see that the preview works
            activate(service, "seek_start")
            time.sleep(1)
            activate(service, "monitor_play")
            time.sleep(3)
            activate(service, "monitor_play")
            time.sleep(1)
            for workspace in WORKSPACES:
                activate(service, f"workspace_{workspace}")
                if workspace == "color":
                    # Show the commands and settings of a clip
                    activate(service, "select_timeline_clip")
                time.sleep(4)
                screenshot(f"{label}-{workspace}", display)
                if program.poll() is not None or main_window() is None:
                    problems.append(f"no answer after opening the workspace {workspace}")
                    break
            if label == "desktop":
                # Nothing to cut at the end, so a message is shown above the timeline
                activate(service, "workspace_edit")
                activate(service, "seek_end")
                time.sleep(3)
                activate(service, "cut_timeline_clip")
                time.sleep(0.3)
                screenshot(f"{label}-message", display)
                # A click on the picture shows a frame, to move it with the mouse. This is about the middle of the preview.
                activate(service, "seek_start")
                time.sleep(2)
                mouse = ["xdotool", "mousemove", "940", "340"]
                subprocess.run([*mouse, "click", "1"], env=environment, check=False)
                time.sleep(3)
                screenshot(f"{label}-frame", display)
                subprocess.run([*mouse, "mousedown", "1"], env=environment, check=False)
                for _ in range(10):
                    time.sleep(0.1)
                    subprocess.run(["xdotool", "mousemove_relative", "12", "6"], env=environment, check=False)
                subprocess.run(["xdotool", "mouseup", "1"], env=environment, check=False)
                time.sleep(3)
                screenshot(f"{label}-moved", display)
                # A clip with picture and sound has the most settings
                subprocess.run(["xdotool", "mousemove", "1555", "890", "click", "1"], env=environment, check=False)
                time.sleep(3)
                screenshot(f"{label}-video", display)
            if label == "laptop":
                # The side panels start collapsed on small screens
                activate(service, "workspace_edit")
                activate(service, "project_bin")
                time.sleep(3)
                screenshot(f"{label}-panel", display)
        if program.poll() is None:
            # Close like a user does, to notice crashes on exit
            if service is None:
                subprocess.run(["pkill", "-TERM", "-x", "verna"], check=False)
            else:
                # Nothing left to save after this, so there should be no question
                for _ in range(20):
                    activate(service, "edit_undo")
                time.sleep(2)
                quitting = subprocess.Popen(["gdbus", "call", "--session", "--dest", service, "--object-path", WINDOW_PATH,
                                             "--method", "org.kde.KMainWindow.activateAction", "file_quit"],
                                            stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
                try:
                    program.wait(20)
                except subprocess.TimeoutExpired:
                    screenshot(f"{label}-question", display)
                    subprocess.run(["xdotool", "key", "--clearmodifiers", "alt+n"], env=environment, check=False)
                quitting.kill()
            try:
                program.wait(60)
            except subprocess.TimeoutExpired:
                problems.append("the program did not close")
                screenshot(f"{label}-close", display)
                subprocess.run(["pkill", "-KILL", "-x", "verna"], check=False)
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


if __name__ == "__main__":
    # Exercise the installed Verna catalog even on the English CI desktop.
    polish = gettext.translation("verna", localedir="/usr/share/locale", languages=["pl"])
    if polish.gettext("Verna Studio Project") == "Verna Studio Project":
        sys.exit("Missing Polish project translation in verna.mo")
    shots.mkdir(exist_ok=True)
    clips = make_media()
    results = [try_size(90 + index, label, size, clips) for index, (label, size) in enumerate(SIZES.items())]
    sys.exit(0 if all(results) else 1)
