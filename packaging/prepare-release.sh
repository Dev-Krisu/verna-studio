#!/usr/bin/env bash
# SPDX-FileCopyrightText: 2026 Verna Studio contributors
# SPDX-License-Identifier: GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
# Run from a checkout with both portable artifacts unpacked in packages/.
set -euo pipefail
shopt -s nullglob
images=(packages/Verna-Studio-*-x86_64.AppImage)
archives=(packages/"Verna Studio "*' Windows x64.zip')
if (( ${#images[@]} != 1 || ${#archives[@]} != 1 )); then
    echo "Expected exactly one AppImage and one Windows ZIP" >&2
    exit 1
fi

image=${images[0]##*/}
archive=${archives[0]##*/}
version=${image#Verna-Studio-}
version=${version%-x86_64.AppImage}
if [[ ! $version =~ ^[0-9]+\.[0-9]+\.[0-9]+$ || $archive != "Verna Studio $version Windows x64.zip" ]]; then
    echo "Package versions do not match" >&2
    exit 1
fi
(
    cd packages
    for package in "$image" "$archive"; do
        digest=$(sha256sum "$package")
        read -r expected _ < "$package.sha256"
        [[ ${digest%% *} == "$expected" ]] || { echo "Invalid checksum for $package" >&2; exit 1; }
    done
    unzip -tq "$archive"
)

# A fresh directory prevents files from earlier builds reaching the manifest.
mkdir release
base="Verna-Studio-$version"
commit=$(git rev-parse HEAD)
cp "packages/$image" release/
cp "packages/$archive" "release/$base-Windows-x64.zip"
git archive --format=tar.gz --prefix="$base/" -o "release/$base-source.tar.gz" "$commit"
git show "$commit:docs/release-notes.md" > release/RELEASE-NOTES.md
printf 'Verna Studio %s\nSource commit %s\n' "$version" "$commit" > release/BUILD.txt
cd release
sha256sum "$image" "$base-Windows-x64.zip" "$base-source.tar.gz" BUILD.txt RELEASE-NOTES.md > SHA256SUMS
sha256sum --strict -c SHA256SUMS
