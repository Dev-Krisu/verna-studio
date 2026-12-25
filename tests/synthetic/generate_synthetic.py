#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 Verna Studio contributors
# SPDX-License-Identifier: GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
"""Generate synthetic Kdenlive projects for stability/performance testing.

The projects use color producers (no media files needed) and clone the
structure of tests/dataset/test-mix.kdenlive, which the current loaders
already handle.

Profiles:
  medium  ~400 timeline clips on 10 tracks (everyday regression baseline)
  stress ~2000 timeline clips on 16 tracks (finding limits)

Usage:
  python3 tests/synthetic/generate_synthetic.py medium
  python3 tests/synthetic/generate_synthetic.py stress --out /tmp/stress.kdenlive
"""

import argparse
import copy
import random
import sys
import xml.etree.ElementTree as ET
from pathlib import Path

FPS = 25
PROD_LEN = 250  # frames per bin color clip (10 s at 25 fps)

PALETTE = [
    "0xff0000ff", "0x00ff00ff", "0x0000ffff", "0xffff00ff", "0xff00ffff",
    "0x00ffffff", "0xff8000ff", "0x8000ffff", "0x0080ffff", "0x80ff00ff",
    "0xff0080ff", "0x808080ff", "0x404040ff", "0xc0c0c0ff", "0x800000ff",
    "0x008000ff", "0x000080ff", "0x808000ff", "0x800080ff", "0x008080ff",
    "0xff4040ff", "0x40ff40ff", "0x4040ffff", "0xffff40ff",
]

PROFILES = {
    "medium": {
        "bin_clips": 24,
        "video_tracks": [120, 40, 40, 30, 30, 20],
        "audio_tracks": [30, 30, 20, 20],
        "dur": (25, 75),
    },
    "stress": {
        "bin_clips": 48,
        "video_tracks": [600] + [100] * 9,
        "audio_tracks": [80] * 6,
        "dur": (25, 50),
    },
}


def tc(frames):
    """Frames to MLT timecode HH:MM:SS.mmm at FPS."""
    ms = frames * 1000 // FPS
    h, ms = divmod(ms, 3600000)
    m, ms = divmod(ms, 60000)
    s, ms = divmod(ms, 1000)
    return f"{h:02d}:{m:02d}:{s:02d}.{ms:03d}"


def set_prop(el, name, text):
    for p in el.findall("property"):
        if p.get("name") == name:
            p.text = text
            return
    p = ET.SubElement(el, "property", {"name": name})
    p.text = text


def get_prop(el, name, default=None):
    for p in el.findall("property"):
        if p.get("name") == name:
            return p.text
    return default


counters = {"playlist": 0, "tractor": 0, "transition": 0, "filter": 100}


def fresh_id(kind):
    counters[kind] += 1
    prefix = {"playlist": "playlist", "tractor": "tractor",
              "transition": "transition", "filter": "filter"}[kind]
    return f"{prefix}{counters[kind]}"


def make_entry(producer_id, bin_id, in_frames, dur_frames):
    e = ET.Element("entry", {
        "producer": producer_id,
        "in": tc(in_frames),
        "out": tc(in_frames + dur_frames - 1),
    })
    p = ET.SubElement(e, "property", {"name": "kdenlive:id"})
    p.text = str(bin_id)
    return e


def fill_playlist(pl, items):
    """items: list of ('blank', frames) or ('entry', producer_id, bin_id, in_f, dur_f)."""
    for child in list(pl):
        if child.tag in ("entry", "blank"):
            pl.remove(child)
    total = 0
    for it in items:
        if it[0] == "blank":
            ET.SubElement(pl, "blank", {"length": tc(it[1])})
            total += it[1]
        else:
            _, pid, bid, in_f, dur_f = it
            pl.append(make_entry(pid, bid, in_f, dur_f))
            total += dur_f
    return total


def clip_items(rng, count, dur_range, leading_blank, producers):
    items = []
    if leading_blank:
        items.append(("blank", leading_blank))
    for i in range(count):
        dur = rng.randint(*dur_range)
        pid, bid = producers[rng.randrange(len(producers))]
        in_f = rng.randint(0, PROD_LEN - dur)
        items.append(("entry", pid, bid, in_f, dur))
        if i + 1 < count and rng.random() < 0.2:
            items.append(("blank", rng.randint(25, 125)))
    return items


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("profile", choices=sorted(PROFILES))
    ap.add_argument("--out", default=None, help="output .kdenlive path")
    ap.add_argument("--seed", type=int, default=42)
    args = ap.parse_args()
    spec = PROFILES[args.profile]
    rng = random.Random(args.seed)

    repo = Path(__file__).resolve().parents[2]
    template_path = repo / "tests" / "dataset" / "test-mix.kdenlive"
    tree = ET.parse(template_path)
    root = tree.getroot()
    by_id = {el.get("id"): el for el in root if el.get("id")}

    # --- profile: 1080p25 ---
    prof = root.find("profile")
    prof.set("width", "1920")
    prof.set("height", "1080")
    prof.set("frame_rate_num", "25")
    prof.set("frame_rate_den", "1")
    prof.set("display_aspect_num", "16")
    prof.set("display_aspect_den", "9")
    prof.set("sample_aspect_num", "1")
    prof.set("sample_aspect_den", "1")
    prof.set("progressive", "1")
    prof.set("colorspace", "709")
    prof.set("description", "Synthetic stress test 1080p25")

    prod_template = by_id["producer0"]
    black = by_id["black_track"]
    main_bin = by_id["main_bin"]
    set_prop(main_bin, "kdenlive:docproperties.profile", "atsc_1080p_25")
    set_prop(main_bin, "kdenlive:docproperties.activeTrack",
             str(1 + len(spec["audio_tracks"])))

    # --- bin color producers ---
    producers = []  # (producer_id, bin_id)
    new_producers = []
    for i in range(spec["bin_clips"]):
        p = copy.deepcopy(prod_template)
        pid = f"producer{i}"
        bid = 100 + i
        p.set("id", pid)
        p.set("in", tc(0))
        p.set("out", tc(PROD_LEN - 1))
        set_prop(p, "length", str(PROD_LEN))
        set_prop(p, "resource", PALETTE[i % len(PALETTE)])
        set_prop(p, "kdenlive:clipname", f"Synthetic color {i}")
        set_prop(p, "kdenlive:duration", tc(PROD_LEN))
        set_prop(p, "kdenlive:id", str(bid))
        new_producers.append(p)
        producers.append((pid, bid))

    for child in list(main_bin):
        if child.tag == "entry":
            main_bin.remove(child)
    for pid, _bid in producers:
        main_bin.append(ET.Element("entry", {
            "producer": pid, "in": tc(0), "out": tc(PROD_LEN - 1)}))

    # --- templates ---
    vid_pl_a_t, vid_pl_b_t, vid_tractor_t = by_id["playlist4"], by_id["playlist5"], by_id["tractor2"]
    aud_pl_a_t, aud_pl_b_t, aud_tractor_t = by_id["playlist0"], by_id["playlist1"], by_id["tractor0"]
    main_tractor_t = by_id["tractor4"]
    mix_template = None
    for ch in main_tractor_t.findall("transition"):
        if get_prop(ch, "mlt_service") == "mix":
            mix_template = ch
            break

    def build_video_track(clip_count, leading):
        items_a = clip_items(rng, clip_count, spec["dur"], leading, producers)
        items_b = clip_items(rng, clip_count, spec["dur"], leading, producers)
        pl_a = copy.deepcopy(vid_pl_a_t)
        pl_a.set("id", fresh_id("playlist"))
        total_a = fill_playlist(pl_a, items_a)
        pl_b = copy.deepcopy(vid_pl_b_t)
        pl_b.set("id", fresh_id("playlist"))
        total_b = fill_playlist(pl_b, items_b)
        tr = copy.deepcopy(vid_tractor_t)
        tr.set("id", fresh_id("tractor"))
        for ch in list(tr):
            if ch.tag == "transition":
                tr.remove(ch)
            elif ch.tag == "track":
                # first track -> playlist A, second -> playlist B
                ch.set("producer", pl_a.get("id") if ch.get("producer") == "playlist4" else pl_b.get("id"))
        mix = copy.deepcopy(mix_template)
        mix.set("id", fresh_id("transition"))
        set_prop(mix, "a_track", "0")
        set_prop(mix, "b_track", "1")
        mix.attrib.pop("in", None)
        mix.attrib.pop("out", None)
        tr.append(mix)
        tr.set("in", tc(0))
        tr.set("out", tc(max(total_a, total_b) - 1))
        return [pl_a, pl_b, tr], tr.get("id")

    def build_audio_track(clip_count, leading):
        items = clip_items(rng, clip_count, spec["dur"], leading, producers)
        pl_a = copy.deepcopy(aud_pl_a_t)
        pl_a.set("id", fresh_id("playlist"))
        total = fill_playlist(pl_a, items)
        pl_b = copy.deepcopy(aud_pl_b_t)
        pl_b.set("id", fresh_id("playlist"))
        fill_playlist(pl_b, [])
        tr = copy.deepcopy(aud_tractor_t)
        tr.set("id", fresh_id("tractor"))
        for ch in list(tr):
            if ch.tag == "track":
                ch.set("producer", pl_a.get("id") if ch.get("producer") == "playlist0" else pl_b.get("id"))
            elif ch.tag == "filter":
                ch.set("id", fresh_id("filter"))
        tr.set("in", tc(0))
        tr.set("out", tc(total - 1))
        return [pl_a, pl_b, tr], tr.get("id")

    # --- assemble tracks (audio first, then video, like the template) ---
    track_elements = []
    track_tractor_ids = []
    for n in spec["audio_tracks"]:
        els, tid = build_audio_track(n, rng.randint(0, 250))
        track_elements += els
        track_tractor_ids.append(tid)
    for idx, n in enumerate(spec["video_tracks"]):
        els, tid = build_video_track(n, 0 if idx == 0 else rng.randint(0, 250))
        track_elements += els
        track_tractor_ids.append(tid)

    # --- main tractor ---
    main_tr = copy.deepcopy(main_tractor_t)
    main_tr.set("id", fresh_id("tractor"))
    for ch in list(main_tr):
        if ch.tag in ("track", "transition"):
            main_tr.remove(ch)
    for pos, tid in enumerate(track_tractor_ids, start=1):
        ET.SubElement(main_tr, "track", {"producer": tid})
        mix = copy.deepcopy(mix_template)
        mix.set("id", fresh_id("transition"))
        set_prop(mix, "a_track", "0")
        set_prop(mix, "b_track", str(pos))
        main_tr.append(mix)
    main_id = main_tr.get("id")

    # --- rebuild root children ---
    for child in list(root):
        root.remove(child)
    root.append(prof)
    for p in new_producers:
        root.append(p)
    root.append(main_bin)
    root.append(black)
    for el in track_elements:
        root.append(el)
    root.append(main_tr)
    root.set("producer", "main_bin")

    out = Path(args.out) if args.out else Path(__file__).with_name(
        f"synthetic-{args.profile}.kdenlive")
    tree.write(out, encoding="utf-8", xml_declaration=True)

    total_clips = sum(spec["video_tracks"]) * 2 + sum(spec["audio_tracks"])
    print(f"{args.profile}: {len(producers)} bin clips, "
          f"{len(spec['video_tracks'])} video + {len(spec['audio_tracks'])} audio tracks, "
          f"~{total_clips} timeline entries -> {out} (main tractor {main_id})")
    return 0


if __name__ == "__main__":
    sys.exit(main())
