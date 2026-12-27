# SPDX-FileCopyrightText: 2026 Verna Studio contributors
# SPDX-License-Identifier: GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
"""Complete a staged Verna installation with its MSYS2 UCRT64 runtime."""

import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

import pefile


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
    for tool in ("melt.exe", "ffmpeg.exe", "ffplay.exe", "ffprobe.exe"):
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
    env["QT_QPA_PLATFORM"] = "offscreen"
    with tempfile.TemporaryDirectory() as work:
        report = Path(work) / "setup.json"
        subprocess.run([root / "bin/verna.exe", "--setup-report", report],
                       cwd=work, env=env, check=True, timeout=120)
        setup = json.loads(report.read_text(encoding="utf-8"))
    for group, required in (
        ("enabledEffects", {"verna.blur", "verna.circle", "verna.pixels"}),
        ("enabledTransitions", {"dissolve", "verna.circle", "verna.spin"}),
    ):
        print(group, len(setup[group]))
        missing = required.difference(setup[group])
        if missing:
            raise RuntimeError(f"Missing {group} in portable build: {sorted(missing)}")


if __name__ == "__main__":
    source, destination = (Path(arg).resolve() for arg in sys.argv[1:])
    if source == destination or not (destination / "bin/verna.exe").is_file():
        sys.exit("Expected the UCRT64 prefix and a separate staged Verna installation")
    stage(source, destination)
    verify(destination)
