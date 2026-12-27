#!/usr/bin/env bash
# SPDX-FileCopyrightText: none
# SPDX-License-Identifier: CC0-1.0
set -euo pipefail

bash .github/install-arch.sh curl qt6-wayland qt6-5compat sdl2-compat sdl3 \
    lilv movit opencv rtaudio libplacebo libpulse alsa-lib jack2
git config --global --add safe.directory "$PWD"
cmake -B build-appimage -G Ninja -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_INSTALL_PREFIX=/usr -DCMAKE_CXX_FLAGS=-fpch-preprocess \
    -DCMAKE_CXX_COMPILER_LAUNCHER=ccache -DCMAKE_C_COMPILER_LAUNCHER=ccache \
    -DBUILD_TESTING=OFF -DBUILD_RUN_QMLLINT=OFF -DFETCH_OTIO=OFF
ccache --zero-stats
cmake --build build-appimage
ccache --show-stats
chown -R "$(stat -c %u:%g .)" "$CCACHE_DIR"
bash packaging/appimage/build.sh
chown "$(stat -c %u:%g .)" Verna-*.AppImage*
