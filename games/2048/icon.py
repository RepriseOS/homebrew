#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""The 55 x 55 icon: the 2048 tile of Rockbox's tile strip, scaled up."""

import struct
import sys
import zlib
from pathlib import Path

SIDE = 48
ICON = 55


def read_png(path):
    data = Path(path).read_bytes()
    offset, width, height, idat = 8, 0, 0, bytearray()
    while offset < len(data):
        length, kind = struct.unpack_from(">I4s", data, offset)
        body = data[offset + 8 : offset + 8 + length]
        offset += length + 12
        if kind == b"IHDR":
            width, height = struct.unpack_from(">II", body)
        elif kind == b"IDAT":
            idat += body
    raw = zlib.decompress(idat)
    stride = width * 3
    rows, previous = [], bytearray(stride)
    for y in range(height):
        kind = raw[y * (stride + 1)]
        row = bytearray(raw[y * (stride + 1) + 1 : (y + 1) * (stride + 1)])
        for i in range(stride):
            a = row[i - 3] if i >= 3 else 0
            b = previous[i]
            c = previous[i - 3] if i >= 3 else 0
            if kind == 1:
                row[i] = (row[i] + a) & 255
            elif kind == 2:
                row[i] = (row[i] + b) & 255
            elif kind == 3:
                row[i] = (row[i] + (a + b) // 2) & 255
            elif kind == 4:
                p = a + b - c
                pa, pb, pc = abs(p - a), abs(p - b), abs(p - c)
                row[i] = (
                    row[i] + (a if pa <= pb and pa <= pc else b if pb <= pc else c)
                ) & 255
        rows.append(row)
        previous = row
    return width, rows


def main(strip, out):
    width, rows = read_png(strip)
    count = width // SIDE
    first = (count - 1 - 11) * SIDE  # tiles[0] is 131072, the 2048 tile is 2**11
    tile = [row[first * 3 : (first + SIDE) * 3] for row in rows]
    # The strip's number sits below the tile's middle; the icon centres it.
    text_rows = [
        y
        for y in range(SIDE)
        if any(tile[y][x * 3] > 240 and tile[y][x * 3 + 2] > 200 for x in range(SIDE))
    ]
    shift = round((text_rows[0] + text_rows[-1]) / 2 - (SIDE - 1) / 2)
    lines = []
    for y in range(ICON):
        line = bytearray(b"\0")
        sy = min(max(y * SIDE / ICON + shift, 0), SIDE - 1)
        for x in range(ICON):
            sx = x * SIDE / ICON
            x0, y0 = int(sx), int(sy)
            x1, y1 = min(x0 + 1, SIDE - 1), min(y0 + 1, SIDE - 1)
            fx, fy = sx - x0, sy - y0
            for c in range(3):
                top = tile[y0][x0 * 3 + c] * (1 - fx) + tile[y0][x1 * 3 + c] * fx
                bottom = tile[y1][x0 * 3 + c] * (1 - fx) + tile[y1][x1 * 3 + c] * fx
                line.append(round(top * (1 - fy) + bottom * fy))
        lines.append(bytes(line))

    def chunk(kind, body):
        return (
            struct.pack(">I", len(body))
            + kind
            + body
            + struct.pack(">I", zlib.crc32(kind + body))
        )

    png = b"\x89PNG\r\n\x1a\n"
    png += chunk(b"IHDR", struct.pack(">IIBBBBB", ICON, ICON, 8, 2, 0, 0, 0))
    png += chunk(b"IDAT", zlib.compress(b"".join(lines), 9))
    png += chunk(b"IEND", b"")
    Path(out).write_bytes(png)


if __name__ == "__main__":
    main(sys.argv[1], sys.argv[2])
