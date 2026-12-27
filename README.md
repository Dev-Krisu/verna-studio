# Verna Studio

[![Build and test](https://github.com/Dev-Krisu/verna/actions/workflows/build.yml/badge.svg?branch=main)](https://github.com/Dev-Krisu/verna/actions/workflows/build.yml)
[![License](https://img.shields.io/badge/license-GPL--3.0-blue)](COPYING)

Verna Studio is a free, open-source video editor for **Windows and Linux**.
Cut a sequence, grade its colors, mix the sound and export the result from
four workspaces that share one timeline. Verna Studio is based on
[Kdenlive](https://kdenlive.org/) and the [MLT framework](https://www.mltframework.org/).

[Install](#install) · [First project](docs/user-guide.md#your-first-project) · [Build from source](docs/build.md) · [Report a bug](https://github.com/Dev-Krisu/verna/issues/new/choose)

![Verna Studio Color workspace with a title preview, color wheels and RGB curves](docs/images/color.png)

## Install

[GitHub Releases](https://github.com/Dev-Krisu/verna/releases) lists published versions.
For a development build, sign in to GitHub, open a successful
[Build and test run](https://github.com/Dev-Krisu/verna/actions/workflows/build.yml?query=branch%3Amain)
and download the artifact for your system. Extract the artifact into an empty folder first.

| System | Actions artifact | Start the editor |
| --- | --- | --- |
| Windows x64 | `verna-windows-zip` | Extract the inner ZIP and run `bin\verna.exe` |
| Linux x86-64 | `verna-linux-appimage` | Make the AppImage executable and run it |

### Windows

Check the ZIP in PowerShell before extracting it. The two hashes should match.

```powershell
Get-FileHash -Algorithm SHA256 -Path ".\Verna Studio *.zip"
Get-Content -Path ".\Verna Studio *.zip.sha256"
```

Keep `bin`, `lib` and `share` together. The portable ZIP has no installer.
Windows SmartScreen may warn about the unsigned executable. Verify the source
and checksum before deciding whether to run it.

### Linux

In the folder containing the AppImage and its checksum, run the following commands.

```bash
sha256sum -c Verna-*.AppImage.sha256 && chmod +x Verna-*.AppImage && ./Verna-*.AppImage
```

Without FUSE, use `./Verna-*.AppImage --appimage-extract-and-run`.
For published packages with a signed checksum list, see the
[verification guide](docs/user-guide.md#verify-a-release).

## Workspaces

| Workspace | Tools |
| --- | --- |
| Edit | Multitrack timeline, clip trimming, titles, effects and transitions |
| Color | Scopes, color wheels, RGB curves and before/after preview |
| Audio | Track mixer, volume controls and equalizer |
| Export | Presets, custom encoding settings and render queue |

![Edit workspace showing the media bin, clip settings and a multitrack project with generated test media](docs/images/edit.png)

Projects use `.verna` by default. You can also open `.kdenlive` files.
Both formats store MLT XML. Keep a backup when moving a project between
editors, especially if it uses custom effects, fonts or external media.

## Coming soon

The [roadmap](docs/plan.md) covers node-based color grading, reusable
templates, animation tools and audio ducking.

## Documentation

- [User guide](docs/user-guide.md) and [project format](docs/fileformat.md)
- [Build instructions](docs/build.md) and [packaging](docs/packaging.md)
- [Architecture](docs/architecture.md) and [coding guidelines](docs/coding.md)
- [Synthetic test projects](tests/synthetic/README.md) and [manual tests](docs/testing-checklist.md)

## Contributing

See [CONTRIBUTING.md](CONTRIBUTING.md) to submit a fix, translation or
reproducible bug report. Follow [SECURITY.md](SECURITY.md) for private
reports of security issues.

## Credits and license

Krzysztof Curkowicz leads Verna Studio's redesign and development.
The project builds on work by the Kdenlive team and contributors listed
in [AUTHORS](AUTHORS). Verna Studio is distributed under the
[GNU General Public License v3](COPYING). See [LICENSES](LICENSES/),
[font licenses](data/fonts/licenses/) and the individual file headers
for third-party terms.
