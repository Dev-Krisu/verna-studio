# Synthetic test projects

Stability/performance test data for Verna Studio. The projects use color
producers only — no media files are needed to open them.

Profiles:

- `medium` — 24 bin clips, 6 video + 4 audio tracks, ~660 timeline entries.
  Everyday regression baseline.
- `stress` — 48 bin clips, 10 video + 6 audio tracks, ~3500 timeline
  entries. Finding limits (opening, scrolling, dragging, undo).

Generate (Python 3, standard library only):

```bash
python3 tests/synthetic/generate_synthetic.py medium
python3 tests/synthetic/generate_synthetic.py stress --seed 7
```

Output lands in `tests/synthetic/out/` (git-ignored). The structure clones
`tests/dataset/test-mix.kdenlive`; if the project checker offers repairs on
open, accept them and note what it reported.
