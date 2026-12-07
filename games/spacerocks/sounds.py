#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""The sound effects, 16-bit mono 22050 Hz PCM WAVs computed from formulas:
python3 sounds.py fire.wav (or thrust, explode, ship, ufo)."""

import math
import random
import struct
import sys
import wave
from pathlib import Path

RATE = 22050
PEAK = 12000


def frames(milliseconds):
    return RATE * milliseconds // 1000


def fade(i, count, edge):
    return min(1.0, i / edge, (count - 1 - i) / edge)


def noise(milliseconds, seed, cutoff):
    """White noise through a one-pole low-pass at `cutoff` Hz."""
    rng = random.Random(seed)
    alpha = 1 - math.exp(-2 * math.pi * cutoff / RATE)
    value, out = 0.0, []
    for _ in range(frames(milliseconds)):
        value += alpha * (rng.uniform(-1, 1) - value)
        out.append(value)
    return out


def fire():
    count = frames(90)
    phase, out = 0.0, []
    for i in range(count):
        hertz = 1200 - 900 * i / count
        phase += hertz / RATE
        square = 1.0 if phase % 1 < 0.5 else -1.0
        out.append(0.5 * square * (1 - i / count) * fade(i, count, frames(3)))
    return out


def thrust():
    count = frames(150)
    return [
        3.0 * v * fade(i, count, frames(20)) for i, v in enumerate(noise(150, 2, 400))
    ]


def explode():
    count = frames(300)
    return [
        4.0 * v * math.exp(-4 * i / count) for i, v in enumerate(noise(300, 3, 1500))
    ]


def ship():
    count = frames(600)
    rumble = noise(600, 4, 700)
    phase, out = 0.0, []
    for i in range(count):
        hertz = 300 - 240 * i / count
        phase += hertz / RATE
        tone = 0.25 * math.sin(2 * math.pi * phase)
        out.append((3.0 * rumble[i] + tone) * math.exp(-3 * i / count))
    return out


def ufo():
    """Four 100 ms notes alternating two tones, whole cycles each, so the
    buffer loops without a click."""
    out = []
    for n in range(4):
        hertz = 600 if n % 2 == 0 else 800
        count = frames(100)
        for i in range(count):
            out.append(
                0.6
                * math.sin(2 * math.pi * hertz * i / RATE)
                * fade(i, count, frames(5))
            )
    return out


SOUNDS = {"fire": fire, "thrust": thrust, "explode": explode, "ship": ship, "ufo": ufo}


def main(out):
    samples = SOUNDS[Path(out).stem]()
    data = bytearray()
    for v in samples:
        data += struct.pack("<h", int(max(-1.0, min(1.0, v)) * PEAK))
    with wave.open(out, "wb") as wav:
        wav.setnchannels(1)
        wav.setsampwidth(2)
        wav.setframerate(RATE)
        wav.writeframes(bytes(data))


if __name__ == "__main__":
    main(sys.argv[1])
