# SPDX-FileCopyrightText: 2026 Verna Studio contributors
# SPDX-License-Identifier: GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
"""Complete a staged Verna installation with its MSYS2 UCRT64 runtime."""

import ctypes
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

import pefile

from check_setup import check_setup


def copy_dependencies(prefix, root):
    # Loadable plugins and helpers are entry points too. Follow normal and
    # delay imports, resolving only DLLs provided by the UCRT64 prefix.
    libraries = {p.name.lower(): p for p in (prefix / "bin").glob("*.dll")}
    pending = list(root.rglob("*.exe")) + list(root.rglob("*.dll"))
    directories = [pefile.DIRECTORY_ENTRY["IMAGE_DIRECTORY_ENTRY_" + kind]
                   for kind in ("IMPORT", "DELAY_IMPORT")]
    while pending:
        with pefile.PE(str(pending.pop()), fast_load=True) as binary:
            binary.parse_data_directories(directories=directories)
            for table in ("DIRECTORY_ENTRY_IMPORT", "DIRECTORY_ENTRY_DELAY_IMPORT"):
                for entry in getattr(binary, table, []):
                    library = libraries.pop(entry.dll.decode("ascii").lower(), None)
                    if library:
                        pending.append(Path(shutil.copy2(library, root / "bin")))


def stage(prefix, root):
    # MSYS2's sdl2-compat loads SDL3 with LoadLibrary. It is invisible to
    # the PE import walker and a missing DLL opens a blocking SDL dialog.
    for tool in ("melt.exe", "ffmpeg.exe", "ffplay.exe", "ffprobe.exe", "SDL3.dll"):
        shutil.copy2(prefix / "bin" / tool, root / "bin")
    for folder in ("bin/data", "lib/mlt", "lib/frei0r-1", "share/mlt",
                   "share/qt6/plugins", "share/qt6/qml", "share/licenses", "share/mime"):
        shutil.copytree(prefix / folder, root / folder, dirs_exist_ok=True)
    for folder in ("share/qt6/translations", "share/kf6"):
        if (prefix / folder).is_dir():
            shutil.copytree(prefix / folder, root / folder, dirs_exist_ok=True)
    (root / "bin/qt.conf").write_text(
        "[Paths]\nPrefix=..\nPlugins=share/qt6/plugins\n"
        "QmlImports=share/qt6/qml\nTranslations=share/qt6/translations\n",
        encoding="utf-8")
    copy_dependencies(prefix, root)


def verify(root):
    # Don't accidentally load build-time DLLs, plugins or profiles from MSYS2.
    env = {k: v for k, v in os.environ.items()
           if not k.startswith(("MLT_", "QT_", "QML", "FREI0R_", "XDG_"))}
    windows = Path(env["SYSTEMROOT"])
    env["PATH"] = os.pathsep.join(map(str, (root / "bin", windows / "System32", windows)))
    # Use the same platform plugin as desktop users. A GUI executable can otherwise
    # wait indefinitely on a native loader error dialog in an unattended session.
    env["QT_QPA_PLATFORM"] = "windows"
    env["QT_FORCE_STDERR_LOGGING"] = "1"
    for item in ("share/qt6/plugins/platforms/qwindows.dll", "share/mlt/profiles/atsc_1080p_25",
                 "share/qt6/qml/org/kde/sonnet/qmldir", "share/qt6/qml/org/kde/sonnet/sonnetquickplugin.dll",
                 "bin/melt.exe", "bin/ffmpeg.exe", "bin/SDL2.dll", "bin/SDL3.dll"):
        if not (root / item).is_file():
            raise RuntimeError(f"Missing portable runtime file {item}")
    kernel = ctypes.windll.kernel32
    previous = kernel.SetErrorMode(kernel.GetErrorMode() | 0x0001 | 0x0002 | 0x8000)
    try:
        with tempfile.TemporaryDirectory() as work:
            # MLT skips unloadable plugins and can still return success.
            probe = subprocess.run([root / "bin/melt.exe", "-query", "filters"],
                                   cwd=work, env=dict(env, MLT_REPOSITORY=str(root / "lib/mlt"),
                                                      MLT_DATA=str(root / "share/mlt"),
                                                      FREI0R_PATH=str(root / "lib/frei0r-1")),
                                   stderr=subprocess.PIPE, stdout=subprocess.DEVNULL,
                                   text=True, errors="replace", timeout=60, check=True)
            print(probe.stderr, file=sys.stderr, flush=True)
            if "failed to dlopen" in probe.stderr.lower():
                raise RuntimeError("Cannot load packaged MLT modules")
            report = Path(work) / "setup.json"
            with subprocess.Popen([root / "bin/verna.exe", "--setup-report", report],
                                  cwd=work, env=env, stdout=sys.stdout, stderr=sys.stderr) as child:
                try:
                    code = child.wait(timeout=120)
                except subprocess.TimeoutExpired:
                    print("Setup report created before timeout:", report.exists(), flush=True)
                    try:
                        if debugger := shutil.which("gdb"):
                            subprocess.run([debugger, "-batch", "-p", str(child.pid),
                                            "-ex", "thread apply all bt 20"], timeout=45, check=False)
                    finally:
                        child.kill()
                    raise
                if code:
                    raise RuntimeError(f"Portable startup failed with Windows status 0x{code:08x}")
            check_setup(report, "")

        # Keep Qt Quick on Direct3D 11. The "software" scene graph has no D3D
        # device, while WARP supplies the normal D3D interface on a hosted VM.
        ui_env = dict(env, QSG_RHI_PREFER_SOFTWARE_RENDERER="1", SDL_AUDIODRIVER="dummy")
        command = [root / "bin/verna.exe", "--check-ui"]
        # Child helpers can retain their working directory after Verna exits.
        # Run outside the report's temporary directory and the build prefix.
        try:
            subprocess.run(command, cwd=root.parent, env=ui_env, timeout=120, check=True)
        except subprocess.CalledProcessError as error:
            print(f"UI check exited with Windows status 0x{error.returncode & 0xffffffff:08x}", flush=True)
            if debugger := shutil.which("gdb"):
                subprocess.run([debugger, "-batch", "-ex", "set pagination off", "-ex", "run",
                                "-ex", "bt 40", "-ex", "info sharedlibrary", "--args", *command],
                               cwd=root.parent, env=ui_env, timeout=150, check=False)
            raise
    finally:
        kernel.SetErrorMode(previous)


if __name__ == "__main__":
    if len(sys.argv) == 3 and sys.argv[1] == "--verify":
        verify(Path(sys.argv[2]).resolve())
    else:
        source, destination = (Path(arg).resolve() for arg in sys.argv[1:])
        if source == destination or not (destination / "bin/verna.exe").is_file():
            sys.exit("Expected the UCRT64 prefix and a separate staged Verna installation")
        stage(source, destination)
