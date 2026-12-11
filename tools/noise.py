#!/usr/bin/env python3
"""Noise between frames, from `dump` captures, and a preview of each output format.

  python3 tools/noise.py /dev/ttyACM0 -n 10 --save out/ramps
  python3 tools/noise.py --files a.bin b.bin c.bin --window 160 656 0 259
  python3 tools/noise.py /dev/ttyACM0 -n 10 --save out/white --raw   (save only)

Takes N frames (or reads raw files saved with dump2png.py --bin), then prints:
- per channel, the histogram of differences between consecutive frames (6-bit codes);
- per output format, the fraction of pixels that change between consecutive frames
  after quantization (what the monitor would show flickering).
With --save, also writes <prefix>_moving.png: white where any frame differs from
the first.
"""
import argparse, collections, os, sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from cap2png import Port, write_png
from dump2png import dump, unpack

# 6-bit channel values to output levels, per format: (R, G, B) functions.
FORMATS = {
    "18 bit (capture)": (lambda v: v, lambda v: v, lambda v: v),
    "RGB565":           (lambda v: v >> 1, lambda v: v, lambda v: v >> 1),
    "RGB332":           (lambda v: v >> 3, lambda v: v >> 3, lambda v: v >> 4),
    "RGB222 (live)":    (lambda v: v >> 4, lambda v: v >> 4, lambda v: v >> 4),
}


def levels(n):
    """Snap to n evenly spaced source levels, thresholds half way between them."""
    return lambda v: (v * (n - 1) + 31) // 63


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("port", nargs="?")
    ap.add_argument("-n", type=int, default=10, help="frames to take from the device")
    ap.add_argument("--files", nargs="+", help="raw dumps instead of the device")
    ap.add_argument("--window", nargs=4, type=int, metavar=("X0", "W", "Y0", "H"),
                    help="dump window (default: the firmware's, 160 656 0 259)")
    ap.add_argument("--levels", type=int, nargs="*", default=[8, 16],
                    help="also preview snapping to N even levels per channel")
    ap.add_argument("--save", help="prefix for the moving-pixel map and raw frames")
    ap.add_argument("--raw", action="store_true", help="with --save: only save the frames (slow hosts)")
    a = ap.parse_args()

    frames = []
    if a.files:
        w, h = (a.window or [160, 656, 0, 259])[1], (a.window or [160, 656, 0, 259])[3]
        for f in a.files:
            frames.append(unpack(open(f, "rb").read(), w, h))
    else:
        if not a.port:
            ap.error("port or --files")
        port = Port(a.port)
        port.command("")
        for i in range(a.n):
            x0, w, y0, h, data = dump(port, a.window or [])
            if not a.raw:
                frames.append(unpack(data, w, h))
            if a.save:
                open(f"{a.save}_{i:02d}.bin", "wb").write(data)
            print(f"frame {i + 1}/{a.n}", end="\r", flush=True)
        print()
        if a.raw:
            return
    h, w = len(frames[0]), len(frames[0][0])
    pairs = list(zip(frames, frames[1:]))
    total = len(pairs) * w * h
    print(f"{len(frames)} frames, {w}x{h}")

    print("\ndifference between consecutive frames, 6-bit codes, per channel:")
    for c, name in enumerate("RGB"):
        hist = collections.Counter(abs(p[y][x][c] - q[y][x][c])
                                   for p, q in pairs for y in range(h) for x in range(w))
        line = "  ".join(f"{d}: {n / total * 100:.3f} %" for d, n in sorted(hist.items())[:6])
        print(f"  {name}  {line}")

    fmts = dict(FORMATS)
    for n in a.levels:
        f = levels(n)
        fmts[f"{n} levels per channel"] = (f, f, f)
    print("\npixels that change between consecutive frames, per output format:")
    for name, fn in fmts.items():
        flips = sum(1 for p, q in pairs for y in range(h) for x in range(w)
                    if any(fn[c](p[y][x][c]) != fn[c](q[y][x][c]) for c in range(3)))
        print(f"  {name:22s} {flips / total * 100:7.3f} %")

    if a.save:
        moving = [[(255, 255, 255) if any(f[y][x] != frames[0][y][x] for f in frames[1:]) else (0, 0, 0)
                   for x in range(w)] for y in range(h)]
        write_png(f"{a.save}_moving.png", moving)
        print(f"\nwrote {a.save}_moving.png")


if __name__ == "__main__":
    main()
