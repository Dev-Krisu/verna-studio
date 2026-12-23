# SPDX-FileCopyrightText: none
# SPDX-License-Identifier: CC0-1.0

# The system of a codespace: the one of .github/workflows/build.yml, with a desktop to use in the browser
FROM archlinux:base-devel

# The same packages as in .github/workflows/build.yml, change both together
RUN pacman -Syu --noconfirm --needed git cmake ninja ccache python dbus ttf-dejavu \
        extra-cmake-modules imath kdoctools ffmpeg frei0r-plugins mlt opentimelineio kddockwidgets \
        karchive kbookmarks kcodecs kcolorscheme kcompletion kconfig kconfigwidgets kcoreaddons kcrash \
        kdbusaddons kfilemetadata kguiaddons ki18n kiconthemes kio kitemviews knewstuff knotifications \
        knotifyconfig ktextwidgets kwidgetsaddons kxmlgui purpose solid qqc2-desktop-style breeze-icons \
        qt6-base qt6-declarative qt6-multimedia qt6-networkauth qt6-svg qt6-imageformats qt6-shadertools \
        xorg-server-xvfb openbox imagemagick gdb procps-ng xdotool \
        fftw libebur128 libsamplerate libxml2 libexif rubberband sox vid.stab ladspa rnnoise \
    && pacman -S --noconfirm --needed tigervnc github-cli less \
    && rm -rf /var/cache/pacman/pkg/*

# noVNC is the page that shows the desktop, websockify connects it to the VNC server. Arch has no packages of them.
RUN git clone -q --depth 1 --branch v1.7.0 https://github.com/novnc/noVNC.git /opt/novnc \
    && git clone -q --depth 1 --branch v0.13.0 https://github.com/novnc/websockify.git /opt/websockify \
    && ln -s vnc.html /opt/novnc/index.html \
    && echo '{"autoconnect": true, "reconnect": true, "resize": "remote"}' > /opt/novnc/defaults.json \
    && git config --system --add safe.directory '*'

# There is no graphics card and no sound card. Without the dummy driver, nothing sets the speed of the playback.
ENV LANG=C.UTF-8 \
    DISPLAY=:1 \
    XDG_RUNTIME_DIR=/tmp/runtime \
    DBUS_SESSION_BUS_ADDRESS=unix:path=/tmp/runtime/bus \
    QT_QPA_PLATFORM=xcb \
    QT_FORCE_STDERR_LOGGING=1 \
    LIBGL_ALWAYS_SOFTWARE=1 \
    SDL_AUDIODRIVER=dummy

# Only /workspaces is kept when the container is built again
ENV CCACHE_DIR=/workspaces/.ccache \
    CCACHE_MAXSIZE=1500M \
    CCACHE_SLOPPINESS=pch_defines,time_macros,include_file_mtime,include_file_ctime
