"""Render fixed General MIDI assets at build time for the iPod mixer."""

import argparse
import struct
import subprocess
import tempfile
import zipfile
from pathlib import Path


def tracks(jar):
    found = set()
    with zipfile.ZipFile(jar) as assets:
        for name in assets.namelist():
            data = assets.read(name)
            if name.endswith(".class"):
                if any(
                    control in data
                    for control in (
                        b"MIDIControl",
                        b"PitchControl",
                        b"TempoControl",
                        b"RateControl",
                    )
                ):
                    return []
                continue
            start = 0
            while (start := data.find(b"MThd\x00\x00\x00\x06", start)) >= 0:
                pos = start + 14
                if pos > len(data):
                    break
                count = int.from_bytes(data[start + 10 : start + 12], "big")
                for _ in range(count):
                    if data[pos : pos + 4] != b"MTrk" or pos + 8 > len(data):
                        break
                    pos += 8 + int.from_bytes(data[pos + 4 : pos + 8], "big")
                else:
                    if count and pos <= len(data):
                        found.add(data[start:pos])
                start += 4
    return sorted(found)


def pack(jar, bank, renderer, output, linear_volume=False):
    midi = tracks(jar)
    if not midi:
        output.unlink(missing_ok=True)
        return
    with tempfile.TemporaryDirectory(dir=output.parent) as temp:
        temp = Path(temp)
        result = temp / "music.pcm"
        with result.open("wb") as stream:
            stream.write(b"PMM1" + struct.pack("<I", len(midi)))
            stream.write(bytes(len(midi) * 24))
            entries = []
            for track in midi:
                source, rendered = temp / "song.mid", temp / "song.pcm"
                source.write_bytes(track)
                command = [renderer, bank, source, rendered]
                if linear_volume:
                    command.append("--linear-volume")
                body = int(subprocess.check_output(command, text=True))
                pcm = rendered.read_bytes()
                signature = 2166136261
                for byte in track:
                    signature = ((signature ^ byte) * 16777619) & 0xFFFFFFFF
                offset = stream.tell()
                stream.write(track)
                if stream.tell() & 1:
                    stream.write(bytes(1))
                entries.append(
                    (signature, len(track), offset, stream.tell(), body, len(pcm) // 2)
                )
                stream.write(pcm)
            stream.seek(8)
            for entry in entries:
                stream.write(struct.pack("<6I", *entry))
        result.replace(output)
    print(f"{len(midi)} MIDI tracks, {output.stat().st_size:,} bytes in {output.name}")


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--linear-volume", action="store_true")
    for name in ("jar", "bank", "renderer", "output"):
        p.add_argument(name, type=Path)
    pack(**vars(p.parse_args()))
