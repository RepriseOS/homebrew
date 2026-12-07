#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""The sound effects, 16-bit mono 22050 Hz PCM WAVs computed from formulas:
python3 sounds.py shot.wav (or alien, ship, ufo, march)."""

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


def shot():
    count = frames(120)
    phase, out = 0.0, []
    for i in range(count):
        hertz = 1800 - 1500 * i / count
        phase += hertz / RATE
        square = 1.0 if phase % 1 < 0.5 else -1.0
        out.append(0.5 * square * (1 - i / count) * fade(i, count, frames(3)))
    return out


def alien():
    count = frames(180)
    return [
        4.0 * v * math.exp(-5 * i / count) for i, v in enumerate(noise(180, 3, 2500))
    ]


def ship():
    count = frames(700)
    rumble = noise(700, 4, 600)
    phase, out = 0.0, []
    for i in range(count):
        hertz = 220 - 180 * i / count
        phase += hertz / RATE
        square = 0.3 if phase % 1 < 0.5 else -0.3
        out.append((3.0 * rumble[i] + square) * math.exp(-3 * i / count))
    return out


def ufo():
    """A siren sweeping 500 to 900 Hz and back in 400 ms, whole cycles each
    way, so the buffer loops without a click."""
    count = frames(400)
    phase, out = 0.0, []
    for i in range(count):
        t = i / count
        hertz = 500 + 400 * (1 - abs(2 * t - 1))
        phase += hertz / RATE
        out.append(0.6 * math.sin(2 * math.pi * phase) * fade(i, count, frames(4)))
    return out


def march():
    """One low square note, 90 ms; the game plays it at four speeds."""
    count = frames(90)
    phase, out = 0.0, []
    for i in range(count):
        phase += 110 / RATE
        square = 1.0 if phase % 1 < 0.5 else -1.0
        out.append(0.7 * square * (1 - 0.6 * i / count) * fade(i, count, frames(4)))
    return out


SOUNDS = {"shot": shot, "alien": alien, "ship": ship, "ufo": ufo, "march": march}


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
