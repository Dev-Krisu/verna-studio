# Verna Studio

Video editing with the possibilities of DaVinci Resolve and the simplicity of CapCut.

Verna Studio is a free and open-source video editor for Linux and Windows, built on
[Kdenlive](https://kdenlive.org) and the MLT multimedia framework. It keeps
Kdenlive's professional engine — timeline editing, MLT rendering, the
MLT XML project format (`.verna` and `.kdenlive`) — and redesigns the interface around workspaces:
one clear place for each job, ready-made tiles instead of deep menus, and
advanced options folded under "More" instead of removed.

The interface is in Polish; documentation in this repository is in English.

## What's inside

- **Edit workspace** — media bin, ready-made text styles (titles and captions
  edited in the right panel), effect and transition tiles you can click or
  drag onto the timeline.
- **Color workspace** — sliders, color wheels, curves, scopes and a clip
  strip preview for fast, repeatable looks.
- **Audio workspace** — clip and track tools, an equalizer graph and a
  simplified mixer.
- **Export workspace** — preset tiles by destination (YouTube, TikTok,
  Instagram and more), a range strip instead of the full timeline, live
  picture-format preview and a queue of exports.
- **Magnetic timeline** — clips move, snap and close gaps as one consistent
  operation, with full undo/redo.
- **Start window** — create a project in one click (horizontal, vertical or
  square), with recent projects shown as thumbnail tiles; "More settings"
  opens the full wizard.
- **Settings window** organized by task, with advanced options folded away.

## Getting started

The easiest way to build and run Verna Studio is GitHub Codespaces — no
local toolchain needed. See [Building Verna Studio](docs/build.md): create a
codespace from this branch, run `verna`, and open the desktop link it prints.

New to the program? Start with the [user guide](docs/user-guide.md).

### Linux AppImage (x86-64)

Open a successful [Build and test run](https://github.com/Dev-Krisu/verna/actions/workflows/build.yml), download `verna-linux-appimage` under **Artifacts** and extract the ZIP into an empty folder. In that folder, verify the checksum and run the editor.

```bash
sha256sum -c Verna-*.AppImage.sha256
chmod +x Verna-*.AppImage
./Verna-*.AppImage
```

If FUSE is unavailable, run `./Verna-*.AppImage --appimage-extract-and-run` instead. See [Building the Linux AppImage](docs/build.md#building-the-linux-appimage) for build and verification details.

### Windows

Verna Studio ships for Windows as a **portable ZIP** (no installer, no Authenticode signature):

1. Download `verna-windows-zip` under **Artifacts** in a successful [Build and test run](https://github.com/Dev-Krisu/verna/actions/workflows/build.yml). Extract the artifact, then extract the enclosed `Verna Studio <version> Windows x64.zip` with its full directory structure.
2. Run `bin/verna.exe`. The bundled fonts are registered for your user automatically on first start.
3. Because the package is not signed, Windows SmartScreen may show "Windows protected your PC". Select **More info** → **Run anyway** to start the program.

See [Building on Windows (MSYS2)](docs/build.md#building-on-windows-msys2) for how the package is built.

## Documentation

- [Build instructions](docs/build.md) — Codespaces, Linux, Windows/macOS via Craft
- [User guide](docs/user-guide.md) — first project, workspaces, export
- [Architecture](docs/architecture.md) — how the program is put together
- [Coding](docs/coding.md) — locales, settings, effects data
- [Project file format](docs/fileformat.md) — the `.kdenlive` XML format
- [Redesign plan](docs/plan.md) — where Verna Studio is heading
- [Suite design playbook](docs/suite-design-playbook.md) — shared design rules
  for Verna Studio and future redesigns of darktable and Inkscape
- [Synthetic test projects](tests/synthetic/README.md) — large generated
  projects for stability and performance testing
- [Packaging](docs/packaging.md) — upstream packaging channels (reference)

## Contributing

See [CONTRIBUTING.md](CONTRIBUTING.md). Bug reports and pull requests are
welcome on GitHub.

## Credits and license

Verna Studio is based on Kdenlive, developed by the Kdenlive team and many
contributors — see [AUTHORS](AUTHORS) for the full list. Verna Studio's
redesign and development are by Krzysztof Curkowicz.

Licensed under the GNU General Public License v3.0; see [COPYING](COPYING).
