#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""The 55 x 55 icon: the ship and an asteroid of the game's vertex tables as
outlines on black, drawn four times larger and averaged down.

The vertex tables are Rockbox's apps/plugins/spacerocks.c, Copyright (C) 2006
Mat Holton. Rockbox is GPL-2.0-or-later; this version is GPL-3.0-only."""

import struct
import sys
import zlib
from pathlib import Path

ICON = 55
OVER = 4
SIDE = ICON * OVER
BLACK = (0, 0, 0)
SHIP = (200, 200, 200)
ASTEROID = (230, 200, 100)

# game.c's ship_vertices and asteroid_one.
SHIP_VERTICES = [(0, -6), (4, 6), (0, 2), (-4, 6)]
ASTEROID_VERTICES = [
    (-2, -12),
    (4, -8),
    (8, -14),
    (16, -5),
    (14, 0),
    (20, 2),
    (12, 14),
    (-4, 14),
    (-10, 6),
    (-10, -8),
]


def line(pixels, x0, y0, x1, y1, color):
    dx, dy = abs(x1 - x0), -abs(y1 - y0)
    sx, sy = (1 if x0 < x1 else -1), (1 if y0 < y1 else -1)
    err = dx + dy
    while True:
        for ox in range(-2, 3):
            for oy in range(-2, 3):
                x, y = x0 + ox, y0 + oy
                if 0 <= x < SIDE and 0 <= y < SIDE and ox * ox + oy * oy <= 5:
                    pixels[y][x] = color
        if x0 == x1 and y0 == y1:
            return
        e2 = 2 * err
        if e2 >= dy:
            err += dy
            x0 += sx
        if e2 <= dx:
            err += dx
            y0 += sy


def polygon(pixels, vertices, scale, cx, cy, color):
    points = [(round(cx + x * scale), round(cy + y * scale)) for x, y in vertices]
    for (x0, y0), (x1, y1) in zip(points, points[1:] + points[:1]):
        line(pixels, x0, y0, x1, y1, color)


def main(out):
    pixels = [[BLACK] * SIDE for _ in range(SIDE)]
    polygon(pixels, ASTEROID_VERTICES, 1.45 * OVER, 31 * OVER, 22 * OVER, ASTEROID)
    polygon(pixels, SHIP_VERTICES, 1.9 * OVER, 14 * OVER, 40 * OVER, SHIP)
    rows = []
    for y in range(ICON):
        row = bytearray(b"\0")
        for x in range(ICON):
            for c in range(3):
                total = sum(
                    pixels[y * OVER + oy][x * OVER + ox][c]
                    for oy in range(OVER)
                    for ox in range(OVER)
                )
                row.append(round(total / (OVER * OVER)))
        rows.append(bytes(row))

    def chunk(kind, body):
        return (
            struct.pack(">I", len(body))
            + kind
            + body
            + struct.pack(">I", zlib.crc32(kind + body))
        )

    png = b"\x89PNG\r\n\x1a\n"
    png += chunk(b"IHDR", struct.pack(">IIBBBBB", ICON, ICON, 8, 2, 0, 0, 0))
    png += chunk(b"IDAT", zlib.compress(b"".join(rows), 9))
    png += chunk(b"IEND", b"")
    Path(out).write_bytes(png)


if __name__ == "__main__":
    main(sys.argv[1])
