#!/usr/bin/env python3
"""One whole frame from the test app's `dump` command (binary, CRC checked) to PNG.

  python3 tools/dump2png.py /dev/cu.usbmodem21101 out.png [--window x0 w y0 h]

Writes out.png (full window, 6-bit values scaled to 8 bits), out_2x.png
(lines doubled) and, with --bin, the raw packed data.
"""
import argparse, os, re, sys, time, zlib

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from cap2png import Port, write_png

HEAD = re.compile(rb"dump x0 (\d+) w (\d+) y0 (\d+) h (\d+) bpp 18 bytes (\d+) crc ([0-9A-F]{8})\r\n")


def dump(port, args, timeout=10.0):
    with port.cv:
        port.buf = b""
    os.write(port.fd, ("dump " + " ".join(map(str, args))).strip().encode() + b"\r")
    end = time.time() + timeout
    with port.cv:
        while True:
            m = HEAD.search(port.buf)
            if m and len(port.buf) >= m.end() + int(m.group(5)):
                break
            if b"error:" in port.buf and port.buf.rstrip().endswith(b">"):
                raise RuntimeError(port.buf.decode(errors="replace").strip())
            left = end - time.time()
            if left <= 0:
                raise TimeoutError(f"dump: got {len(port.buf)} bytes")
            port.cv.wait(left)
        data = port.buf[m.end():m.end() + int(m.group(5))]
    x0, w, y0, h = (int(m.group(i)) for i in range(1, 5))
    if zlib.crc32(data) != int(m.group(6), 16):
        raise ValueError("CRC mismatch")
    return x0, w, y0, h, data


def unpack(data, w, h):
    rb = (w * 18 + 7) // 8
    rows = []
    for y in range(h):
        v = int.from_bytes(data[y * rb:(y + 1) * rb], "little")
        row = []
        for x in range(w):
            p = v >> (18 * x) & 0x3FFFF
            row.append((p >> 12 & 63, p >> 6 & 63, p & 63))
        rows.append(row)
    return rows


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("port")
    ap.add_argument("out")
    ap.add_argument("--window", nargs=4, type=int, metavar=("X0", "W", "Y0", "H"),
                    help="default: the firmware's (160 656 0 259)")
    ap.add_argument("--bin", help="also save the raw packed data here")
    a = ap.parse_args()

    port = Port(a.port)
    port.command("")
    t = time.time()
    x0, w, y0, h, data = dump(port, a.window or [])
    print(f"{w}x{h} from x0 {x0} y0 {y0}, {len(data)} bytes in {time.time() - t:.2f} s, CRC ok")
    if a.bin:
        with open(a.bin, "wb") as f:
            f.write(data)

    to8 = lambda v: (v << 2) | (v >> 4)
    rows = [[tuple(to8(c) for c in p) for p in r] for r in unpack(data, w, h)]
    write_png(a.out, rows)
    root, ext = os.path.splitext(a.out)
    write_png(f"{root}_2x{ext}", [r for r in rows for _ in (0, 1)])


if __name__ == "__main__":
    main()
