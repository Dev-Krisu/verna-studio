#!/usr/bin/env bash
# SPDX-FileCopyrightText: none
# SPDX-License-Identifier: CC0-1.0
set -euo pipefail

pacman -Syu --noconfirm --needed git cmake ninja ccache python dbus ttf-dejavu \
  extra-cmake-modules imath kdoctools ffmpeg frei0r-plugins mlt opentimelineio kddockwidgets \
  karchive kbookmarks kcodecs kcolorscheme kcompletion kconfig kconfigwidgets kcoreaddons kcrash \
  kdbusaddons kfilemetadata kguiaddons ki18n kiconthemes kio kitemviews knewstuff knotifications \
  knotifyconfig ktextwidgets kwidgetsaddons kxmlgui purpose solid sonnet qqc2-desktop-style breeze-icons \
  qt6-base qt6-declarative qt6-multimedia qt6-networkauth qt6-svg qt6-imageformats qt6-shadertools \
  fftw libebur128 libsamplerate libxml2 libexif rubberband sox vid.stab ladspa rnnoise \
  "$@"
