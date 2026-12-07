#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""The 55 x 55 icon: the top-row invader of Rockbox's alien sheet, scaled
four times, centred on black."""

import struct
import sys
import zlib
from pathlib import Path

ICON = 55
SCALE = 4
ALIEN_W, ALIEN_H = 12, 8  # the sheet is two frames across, three kinds down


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
    return rows


def main(sheet, out):
    rows = read_png(sheet)
    left = (ICON - ALIEN_W * SCALE) // 2
    top = (ICON - ALIEN_H * SCALE) // 2
    lines = []
    for y in range(ICON):
        line = bytearray(b"\0")
        for x in range(ICON):
            sx, sy = (x - left) // SCALE, (y - top) // SCALE
            if 0 <= sx < ALIEN_W and 0 <= sy < ALIEN_H:
                line += rows[sy][sx * 3 : sx * 3 + 3]
            else:
                line += b"\0\0\0"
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
