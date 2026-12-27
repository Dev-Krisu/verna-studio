#!/usr/bin/env bash
# SPDX-FileCopyrightText: 2026 Verna Studio contributors
# SPDX-License-Identifier: GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
# Run in a clean Arch x86_64 build environment, from the repository root.
set -euo pipefail

build="build-appimage"
mkdir -p "$build"
work=$(mktemp -d "$PWD/$build/package.XXXXXX")
app="$work/AppDir"
prefix="$app/usr"
libs="$prefix/shared/lib"

# Do not run downloaded code or embed a runtime before verifying its digest.
fetch() {
    curl -fsSL --retry 4 "https://github.com/$1" -o "$work/$2"
    echo "$3  $work/$2" | sha256sum --check
    chmod +x "$work/$2"
}
fetch VHSgunzo/sharun/releases/download/v0.8.1/sharun-x86_64 sharun \
    18d970f56eca2c527ffd3993b161b6bc340055129db14b394a77cb67d8bbfff9
fetch AppImage/appimagetool/releases/download/1.9.1/appimagetool-x86_64.AppImage appimagetool \
    ed4ce84f0d9caff66f50bcca6ff6f35aae54ce8135408b3fa33abfc3cb384eb0
fetch AppImage/type2-runtime/releases/download/20251108/runtime-x86_64 runtime \
    2fca8b443c92510f1483a883f60061ad09b46b978b2631c807cd873a47ec260d

DESTDIR="$app" cmake --install "$build" --strip > "$build/install.log"
mkdir -p "$prefix/shared/bin" "$libs" "$prefix/lib"
cp -L /usr/bin/{melt,ffmpeg,ffprobe,ffplay} "$prefix/bin/"
cp -a /usr/lib/{mlt-7,frei0r-1} "$prefix/lib/"
mkdir -p "$prefix/lib/qt6"
# Arch ships optional plugins even when their backends are absent. Leave
# unrelated services out of the bundle, and check every remaining ELF below.
# Only omit optional spelling backends. KDE Controls needs the Sonnet QML plugin.
tar -C /usr/lib/qt6 -cf - \
    --exclude=plugins/crypto/libqca-botan.so \
    --exclude=plugins/crypto/libqca-pkcs11.so \
    --exclude=plugins/kf6/kfilemetadata/kfilemetadata_appimageextractor.so \
    --exclude=plugins/kf6/kfilemetadata/kfilemetadata_mobiextractor.so \
    --exclude=plugins/kf6/sonnet \
    --exclude=plugins/platformthemes/libqgtk3.so \
    --exclude=plugins/position --exclude=qml/QtPositioning \
    --exclude=plugins/texttospeech --exclude=qml/QtTextToSpeech \
    --exclude=qml/QtQuick3D --exclude=plugins/sqldrivers \
    plugins qml | tar -C "$prefix/lib/qt6" -xf -
for file in qmldir libsonnetquickplugin.so; do
    test -s "$prefix/lib/qt6/qml/org/kde/sonnet/$file" || { echo "Missing Sonnet QML file: $file" >&2; exit 1; }
done
install -Dm755 /usr/lib/qt6/plugins/sqldrivers/libqsqlite.so \
    "$prefix/lib/qt6/plugins/sqldrivers/libqsqlite.so"
cp -a /usr/share/mlt-7 "$prefix/share/mlt"
cp -a /usr/share/{mime,licenses} "$prefix/share/"
install -Dm644 packaging/appimage/licenses/sharun.txt "$prefix/share/licenses/sharun/LICENSE"
install -Dm644 packaging/appimage/licenses/type2-runtime.txt "$prefix/share/licenses/type2-runtime/LICENSE"
pacman -Q > "$prefix/share/linux-build-packages.txt"
for data in icons/breeze icons/breeze-dark kf6 kxmlgui6 color-schemes qt6/translations movit; do
    if [[ -d /usr/share/$data ]]; then
        mkdir -p "$prefix/share/$(dirname "$data")"
        cp -a "/usr/share/$data" "$prefix/share/$data"
    fi
done
if [[ -d /usr/lib/ladspa ]]; then
    cp -a /usr/lib/ladspa "$prefix/lib/"
fi
cat > "$prefix/bin/qt.conf" <<'CONF'
[Paths]
Prefix=..
Plugins=lib/qt6/plugins
QmlImports=lib/qt6/qml
Translations=share/qt6/translations
CONF

# Include dlopen entry points as well as ordinary ELF dependencies. SDL2
# loads SDL3 dynamically, which in turn discovers audio backends at runtime.
cp -L /usr/lib/{ld-linux-x86-64.so.2,libSDL3.so.0,libasound.so.2,libpulse.so.0,libpulse-simple.so.0} "$libs/"
find "$prefix/lib" "$libs" -type f -name '*.so*' -print0 \
    | xargs -0 ldd "$prefix/bin/"{verna,verna_render,melt,ffmpeg,ffprobe,ffplay} > "$work/ldd.log"
awk '
    /^\// { binary = $0 }
    /=> not found/ { print binary, $0 > "/dev/stderr"; missing = 1 }
    END { exit missing }
' "$work/ldd.log"
awk '$2 == "=>" && $3 ~ /^\// {print $3}' "$work/ldd.log" | sort -u > "$work/libs"
while read -r lib; do
    cp -L "$lib" "$libs/"
done < "$work/libs"

# Hard links preserve /proc/self/exe for Qt. Each helper uses the matching
# loader and libc without exporting LD_LIBRARY_PATH to external programs.
cp "$work/sharun" "$prefix/"
for exe in verna verna_render melt ffmpeg ffplay ffprobe; do
    mv "$prefix/bin/$exe" "$prefix/shared/bin/"
    ln "$prefix/sharun" "$prefix/bin/$exe"
done
# The GUI calls melt, while headless startup and render jobs look up melt-7.
# sharun dispatches by argv[0], so provide both names on both sides.
ln "$prefix/shared/bin/melt" "$prefix/shared/bin/melt-7"
ln "$prefix/sharun" "$prefix/bin/melt-7"
"$prefix/sharun" --gen-lib-path
MLT_REPOSITORY="$prefix/lib/mlt-7" MLT_DATA="$prefix/share/mlt" \
    FREI0R_PATH="$prefix/lib/frei0r-1" QT_QPA_PLATFORM=offscreen \
    timeout 60 "$prefix/bin/melt-7" -query filters > "$work/filters"
grep -Fq 'frei0r.pixeliz0r' "$work/filters"
cp packaging/appimage/AppRun "$app/"
cp "$prefix/share/applications/org.verna.VernaStudio.desktop" "$app/"
cp data/icons/256-apps-verna.png "$app/verna.png"
ln -s verna.png "$app/.DirIcon"

version=$(sed -n 's/^CMAKE_PROJECT_VERSION:STATIC=//p' "$build/CMakeCache.txt")
image="Verna-Studio-${version:?}-x86_64.AppImage"
ARCH=x86_64 "$work/appimagetool" --appimage-extract-and-run \
    --no-appstream --runtime-file "$work/runtime" "$app" "$image"
sha256sum "$image" > "$image.sha256"
