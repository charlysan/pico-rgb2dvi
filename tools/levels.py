#!/usr/bin/env python3
"""Quantization tables from the source's levels.

  python3 tools/levels.py --files bars_*.bin ramp_*.bin --mode nearest
  python3 tools/levels.py /dev/ttyACM0 -n 4 --mode grey --send

Reads `dump` frames (raw files from noise.py --raw / dump2png.py --bin, or
takes them from the board), then per channel:
1. histogram of the 6-bit codes inside the picture; the source's levels
   are the clusters of codes (a level plus about one code of noise);
2. every code maps to its nearest level (thresholds half way between);
3. each level gets an output value (--format rgb332 or rgb565; one
   brightness per level, shared by the channels):
   nearest  per channel, the nearest step (brightest level = full);
   grey     rgb332: all channels on blue's 4 steps (R and G use 0, 2, 5,
            7); rgb565: G exactly twice R and B. Greys stay neutral.
Prints the levels, the `table` lines and the share of pixels that change
between consecutive frames, truncation against the new table. --send
loads the tables into the board.
"""
import argparse, collections, os, sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from cap2png import Port
from dump2png import dump, unpack

OUT_MAX = {"rgb332": (7, 7, 3), "rgb565": (31, 63, 31)}
GREY_RG = (0, 2, 5, 7)
TRUNC = {"rgb332": [[v >> 3 for v in range(64)], [v >> 3 for v in range(64)], [v >> 4 for v in range(64)]],
         "rgb565": [[v >> 1 for v in range(64)], list(range(64)), [v >> 1 for v in range(64)]]}


def clusters(hist, total, min_share):
    """Runs of adjacent codes, each over min_share of the samples (noise spreads a level over its neighbours)."""
    codes = [c for c in range(64) if hist[c] >= total * min_share]
    runs = []
    for c in codes:
        if runs and c - runs[-1][-1] == 1:
            runs[-1].append(c)
        else:
            runs.append([c])
    return [sum(c * hist[c] for c in r) / sum(hist[c] for c in r) for r in runs]


def rnd(x):
    return int(x + 0.5)                     # not round(): half to even splits channels


def table(lv, norm, ch, mode, fmt):
    """norm[k]: the brightness of level k, 0-1, shared by the three channels."""
    if mode == "grey" and fmt == "rgb332":
        outs = [rnd(n * 3) for n in norm]
        outs = [GREY_RG[o] if ch < 2 else o for o in outs]
    elif mode == "grey":                    # rgb565: G exactly twice R and B
        outs = [rnd(n * 31) * (2 if ch == 1 else 1) for n in norm]
    else:
        outs = [rnd(n * OUT_MAX[fmt][ch]) for n in norm]
    return [outs[min(range(len(lv)), key=lambda i: abs(c - lv[i]))] for c in range(64)], outs


def flicker(frames, tabs):
    pairs = list(zip(frames, frames[1:]))
    n = sum(len(f) * len(f[0]) for f in frames[1:])
    flips = sum(1 for p, q in pairs for rp, rq in zip(p, q) for a, b in zip(rp, rq)
                if any(tabs[c][a[c]] != tabs[c][b[c]] for c in range(3)))
    return flips / n * 100 if n else 0.0


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("port", nargs="?")
    ap.add_argument("-n", type=int, default=4, help="frames to take from the board")
    ap.add_argument("--files", nargs="+", help="raw dumps instead of the board")
    ap.add_argument("--window", nargs=4, type=int, metavar=("X0", "W", "Y0", "H"),
                    default=[160, 656, 0, 259], help="the dumps' window (default the firmware's)")
    ap.add_argument("--crop", nargs=4, type=int, metavar=("X", "W", "Y", "H"),
                    default=[9, 640, 19, 240], help="picture inside the dump (default: the profile's)")
    ap.add_argument("--mode", choices=("nearest", "grey"), default="nearest")
    ap.add_argument("--format", choices=("rgb332", "rgb565"), default="rgb332")
    ap.add_argument("--min", type=float, default=0.0005, help="share of samples for a code to count")
    ap.add_argument("--send", action="store_true", help="load the tables into the board")
    a = ap.parse_args()

    port = Port(a.port) if a.port else None
    if port:
        port.command("")
    frames = []
    if a.files:
        for f in a.files:
            frames.append(unpack(open(f, "rb").read(), a.window[1], a.window[3]))
    elif port:
        for i in range(a.n):
            _, w, _, h, data = dump(port, [])
            frames.append(unpack(data, w, h))
            print(f"frame {i + 1}/{a.n}", end="\r", flush=True)
        print()
    else:
        ap.error("port or --files")
    x, w, y, h = a.crop
    frames = [[row[x:x + w] for row in f[y:y + h]] for f in frames]

    lvs = []
    for ch in range(3):
        hist = collections.Counter(p[ch] for f in frames for row in f for p in row)
        lvs.append(clusters(hist, sum(hist.values()), a.min))
    # The same source level in every channel: one brightness per level, the
    # mean of the channels' (each scaled to its brightest), so a grey gets
    # R = G. With different level counts, each channel on its own.
    same = len({len(l) for l in lvs}) == 1
    if same:
        shared = [sum(l[k] / (l[-1] or 1.0) for l in lvs) / 3 for k in range(len(lvs[0]))]
    tabs, lines = [], []
    for ch, name in enumerate("rgb"):
        lv = lvs[ch]
        norm = shared if same else [l / (lv[-1] or 1.0) for l in lv]
        t, outs = table(lv, norm, ch, a.mode, a.format)
        tabs.append(t)
        digits = "{:X}" if a.format == "rgb332" else "{:02X}"
        lines.append(f"table {name} " + "".join(digits.format(v) for v in t))
        print(f"{name.upper()}: {len(lv)} levels, {len(set(outs))} outputs")
        print("   " + "  ".join(f"{l:.1f}>{o}" for l, o in zip(lv, outs)))
    print("levels shared by the channels" if same else "level counts differ: each channel on its own")

    print(f"\n{a.format} {a.mode} tables:")
    for l in lines:
        print(l)
    if len(frames) > 1:
        print("\npixels that change between consecutive frames:")
        print(f"  truncation  {flicker(frames, TRUNC[a.format]):7.3f} %")
        print(f"  {a.mode:10s}  {flicker(frames, tabs):7.3f} %")
    if a.send:
        if not port:
            ap.error("--send needs the port")
        for l in lines:
            port.command(l)
        print("\nsent")


if __name__ == "__main__":
    main()
