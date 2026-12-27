#!/usr/bin/env bash
# SPDX-FileCopyrightText: 2026 Verna Studio contributors
# SPDX-License-Identifier: GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
set -euo pipefail
image=$(realpath "${1:?Expected an AppImage path}")
checker=$(realpath packaging/check_setup.py)
sha256sum -c "$image.sha256"
chmod +x "$image"
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
cd "$work"
export QT_FORCE_STDERR_LOGGING=1
export HOME="$work" XDG_RUNTIME_DIR="$work" QT_QPA_PLATFORM=offscreen QT_QUICK_BACKEND=software
# Exercise the real type-2 runtime without requiring a privileged FUSE mount.
timeout 180 dbus-run-session -- "$image" --appimage-extract-and-run --setup-report "$work/setup.json"
python3 "$checker" "$work/setup.json" appimage
# Exercise KDE Controls and both monitor scenes from the shipped runtime.
unset QT_QUICK_CONTROLS_STYLE QML2_IMPORT_PATH
SDL_AUDIODRIVER=dummy timeout 180 dbus-run-session -- "$image" --appimage-extract-and-run --check-ui
