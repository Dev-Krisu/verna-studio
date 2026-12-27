# User Guide

Welcome to Verna Studio — a video editor built on Kdenlive and MLT, with an
interface organized into workspaces: one clear place for each job.

## Installing and starting

Follow the [installation instructions](../README.md#install) for Windows x64
or Linux x86-64. Development builds are available through GitHub Actions.
For a source build or Codespaces session, see [Building Verna Studio](build.md).

### Verify a release

When a release includes a signature, download `SHA256SUMS`, `SHA256SUMS.asc`
and your package from the same release. Import the maintainer's public key
and check its fingerprint against an independently trusted source.

```bash
gpg --verify SHA256SUMS.asc SHA256SUMS
sha256sum --check --ignore-missing SHA256SUMS
```

Check that the signature matches the expected key and the line for **your
package** says `OK`. On Windows, compare the SHA-256 printed by
`Get-FileHash -Algorithm SHA256 -Path .\Verna-Studio-*-Windows-x64.zip` with
the entry in the verified list. A checksum alone detects file corruption.
It cannot establish who published the package.

## Your first project

The start window opens every time the program starts:

1. Pick a format tile — **Horizontal** (16:9), **Vertical** (9:16) or
   **Square** (1:1) — and a resolution. The frame rate defaults to a sensible
   value for the shape.
2. Click **Create project**. Everything else can be changed later.
3. Need full control (exact size, frame rate, interlacing)? Click
   **More settings…** to open the complete wizard.

Below, **Recent projects** shows your latest projects as tiles with a
thumbnail of the first frame. Click one to open it.

## The window at a glance

- The **left rail** switches workspaces: Edit, Color, Audio, Export.
  Rare modes live under **More** at the bottom of the rail.
- The **☰ button** (top right) holds the classic menus, shortened: New,
  Open, Save and Export on top, then File / Edit / View / Timeline /
  Tools / Settings / Help. Rare actions are grouped under **More** in each
  category. There is no separate menu bar.
- The **left panel** is for choosing things (media, effects, styles).
  The **right panel** shows the settings of whatever you selected.
- The **center** is always the hero: video preview, your photo of work —
  in Verna, the monitor and the timeline.

## Edit workspace

- **Media**: your clips. Drag them to the timeline, or select clips and use
  the timeline bar actions.
- **Text**: ready-made title and caption styles as tiles. Click one and a
  title is added at the playhead, on the track above the film; new titles
  are collected in the "Titles" bin folder. Click a title on the timeline
  (double-click works too) to edit its text, font, color, outline, shadow
  and background in the right panel. The classic title window is still
  available via the **Title editor…** button.
- **Effects**: tiles with example pictures in groups. Click to apply to the
  selected clip (or to the clip under the playhead), drag to drop on a clip.
  With no clip or track selected, sound effects use the clip under the
  playhead on the active audio track first. **All** opens the full searchable list.
- **Transitions** show animated previews. Drag a video transition from the
  gallery or **All** onto a cut between two clips. Dropping another transition
  on the same cut replaces the picture transition and keeps the audio crossfade.
- Dragging clips on the timeline is magnetic by default: neighbors move
  along, gaps close, and the whole move is one undo step.

## Color workspace

Adjust the selected clip with sliders, color wheels and curves; compare
before/after with the switches in the panel. The timeline stays visible in
its compact form so you always see which clip you are coloring.

## Audio workspace

Clip and track tools with an equalizer graph, higher sound tracks on the
timeline for precise work, and a simplified mixer. The listening comparison
switches live in the workspace tools, not buried in-effect parameters.

## Export workspace

1. Choose a destination tile on the left (YouTube, TikTok, Instagram,
   small file, GIF, sound only…).
2. The middle shows the picture with its format markings; use the clip
   strip below it (with range handles) instead of scrolling the timeline.
3. Adjust size, frame rate and quality on the right. The graphics-card
   (hardware encoder) switch is there too.
4. Press **Export** at the bottom-right. Exports can be queued; rare
   options are folded under **Advanced**.

Before rendering, Verna checks the basics (missing media, empty timeline)
and tells you instead of failing halfway.

## Settings

**Settings** in the ☰ menu opens one window organized by task — interface,
timeline, audio, video, export — with advanced switches folded away.
Changes apply immediately; no restart needed for most options.

## Files

Projects are `.verna` files (MLT XML), with `.kdenlive` also supported for
opening. When switching editors, use a copy and check that all media,
fonts and effects are available on the target machine.
Save often; the built-in autosave indicator in the top bar shows when your
work is backed up.

## Tests and synthetic projects

Developers can generate large test projects (hundreds to thousands of
clips, no media files needed) with `tests/synthetic/generate_synthetic.py`
for stability and performance checks — see
[tests/synthetic/README.md](../tests/synthetic/README.md).
