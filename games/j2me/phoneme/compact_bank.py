"""Resample the pinned TimGM bank for the iPod Java game heap."""

import struct
import sys
from array import array
from pathlib import Path


def chunks(data):
    pos = 0
    while pos < len(data):
        tag, size = struct.unpack_from("<4sI", data, pos)
        yield tag, data[pos + 8 : pos + 8 + size]
        pos += 8 + size + size % 2


def compact(tag, data):
    if tag in (b"RIFF", b"LIST"):
        data = data[:4] + b"".join(compact(t, d) for t, d in chunks(data[4:]))
    elif tag == b"smpl":
        samples = array("h")
        samples.frombytes(data)
        if sys.byteorder == "big":
            samples.byteswap()
        filtered = array(
            "h",
            (
                sum(samples[i : i + 8]) // len(samples[i : i + 8])
                for i in range(0, len(samples), 8)
            ),
        )
        if sys.byteorder == "big":
            filtered.byteswap()
        data = filtered.tobytes()
    elif tag == b"shdr":
        data = bytearray(data)
        for pos in range(0, len(data) - 46, 46):
            for field in (20, 24, 28, 32, 36):
                (n,) = struct.unpack_from("<I", data, pos + field)
                struct.pack_into("<I", data, pos + field, n // 8)
    elif tag in (b"igen", b"pgen"):
        data = bytearray(data)
        for pos in range(0, len(data), 4):
            kind, n = struct.unpack_from("<Hh", data, pos)
            if kind in (0, 1, 2, 3):
                struct.pack_into("<h", data, pos + 2, round(n / 8))
            elif kind in (4, 12, 45, 50) and n:
                raise ValueError("unsupported coarse sample offset")
    return struct.pack("<4sI", tag, len(data)) + data + bytes(len(data) % 2)


if __name__ == "__main__":
    source, dest = map(Path, sys.argv[1:])
    dest.write_bytes(
        b"".join(compact(tag, data) for tag, data in chunks(source.read_bytes()))
    )
