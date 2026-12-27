# Verna Studio

[![Build and test](https://github.com/Dev-Krisu/verna-studio/actions/workflows/build.yml/badge.svg?branch=main)](https://github.com/Dev-Krisu/verna-studio/actions/workflows/build.yml)
[![License](https://img.shields.io/badge/license-GPL--3.0-blue)](COPYING)

Verna Studio is a free, open-source video editor for Windows and Linux, built on Kdenlive and the MLT framework. It gives you the simplicity of CapCut with the pro tools of DaVinci Resolve.

Cut clips, grade color, mix audio, and export your video across four focused workspaces that share the same timeline, redesigned to stay out of your way so you can just edit.

**[Download the latest release](https://github.com/Dev-Krisu/verna-studio/releases/latest)** · [Install](#install) · [First project](#first-project) · [Build from source](#build-from-source) · [Report a bug](https://github.com/Dev-Krisu/verna-studio/issues/new/choose)

![Verna Studio’s Edit workspace with a media bin, video preview, and multitrack timeline](docs/images/color.png)

## Install

Open the [latest release](https://github.com/Dev-Krisu/verna-studio/releases/latest) and choose the package for your system under **Assets**.

| Platform | Package | How to start |
| --- | --- | --- |
| Windows x64 | Portable ZIP | Extract the entire archive and run `bin\verna.exe`. Keep `bin`, `lib`, and `share` together. |
| Linux x86-64 | AppImage | Make the downloaded file executable and run it. |

On Linux, open a terminal in the folder containing the AppImage you downloaded. Then make it executable and launch it.

```bash
chmod +x ./Verna-Studio-*.AppImage
./Verna-Studio-*.AppImage
```

If FUSE is unavailable, run `./Verna-Studio-*.AppImage --appimage-extract-and-run`. If a release includes signed checksums, follow the [release verification guide](docs/user-guide.md#verify-a-release).

### Development builds

Sign in to GitHub and open a successful run of [Build and test](https://github.com/Dev-Krisu/verna-studio/actions/workflows/build.yml?query=branch%3Amain) on `main`. Download `verna-windows-zip` or `verna-linux-appimage` under **Artifacts**. Extract the artifact into its own folder. Each artifact includes a `.sha256` file. On Windows, extract the portable ZIP inside the artifact before launching the editor.

## First project

1. Pick a **Horizontal** (16:9), **Vertical** (9:16), or **Square** (1:1) project and choose a resolution.
2. In **Edit**, import your clips into the media bin, then drag them to the timeline.
3. Use **Color** and **Audio** to adjust the picture and sound. Open **Export**, pick a preset, and review the settings before rendering.

Projects are saved as `.verna` files (MLT XML). You can also open `.kdenlive` projects. When moving a project between editors, work from a copy and check that its media, fonts, and effects are available. See the [user guide](docs/user-guide.md) and [project format](docs/fileformat.md) for details.

## Workspaces

| Workspace | What you can do |
| --- | --- |
| **Edit** | Trim and arrange clips on a multitrack timeline. Add titles, effects, and transitions. |
| **Color** | Adjust color with wheels and RGB curves. Check scopes and compare before and after. |
| **Audio** | Adjust clip and track levels, shape sound with the equalizer, and balance tracks in the mixer. |
| **Export** | Choose a preset for YouTube, TikTok, GIF, or audio only, or set your own encoding options and queue renders. |

[See the Color workspace](docs/images/color.png) · [Read the roadmap](docs/plan.md)

## Build from source

Follow the [build guide](docs/build.md) for Linux, Windows with MSYS2, or GitHub Codespaces. The main dependencies include Qt 6.10 or later, KDE Frameworks 6.21 or later, and MLT 7.42 or later.

In [GitHub Codespaces](docs/build.md#building-in-github-codespaces), run `verna` to build and start the editor, then open the forwarded desktop on port `6080`. Run `verna test` to execute the test suite. The Codespaces desktop currently runs without audio.

[Architecture](docs/architecture.md) · [Packaging](docs/packaging.md) · [Coding guidelines](docs/coding.md) · [Manual test checklist](docs/testing-checklist.md) · [Synthetic test projects](tests/synthetic/README.md)

## Contributing

See the [contribution guide](CONTRIBUTING.md) to submit a fix, translation, or reproducible bug report. Follow the [security policy](SECURITY.md) to report security issues privately.

## Credits and license

Krzysztof Curkowicz leads Verna Studio’s redesign and development. The project builds on work by the Kdenlive team and the contributors listed in [AUTHORS](AUTHORS).

Verna Studio is distributed under the [GNU General Public License v3](COPYING). See [LICENSES](LICENSES/), the [font licenses](data/fonts/licenses/), and individual file headers for third-party terms.
