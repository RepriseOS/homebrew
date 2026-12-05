"""Package Bounce with the handset's three OTA ringing tones as MIDI."""

import os
import struct
import subprocess
import sys
import zipfile


def midi(data):
    bits = "".join(f"{byte:08b}" for byte in data)
    offset = 0

    def read(count):
        nonlocal offset
        value = int(bits[offset : offset + count], 2)
        offset += count
        return value

    # The three cues each contain one unnamed basic song and one non-looping pattern.
    header = [read(n) for n in (8, 8, 7, 3, 4, 8, 3, 2, 4)]
    if header != [2, 74, 29, 1, 0, 1, 0, 0, 0]:
        raise ValueError("unexpected Nokia ringtone header")
    track = bytearray()
    octave = 1
    for _ in range(read(8)):
        command = read(3)
        if command == 4:
            if read(5) != 14:
                raise ValueError("unexpected tempo")
            track.extend(b"\x00\xff\x51\x03" + (375000).to_bytes(3, "big"))  # 160 BPM
        elif command == 3:
            if read(2) != 0:
                raise ValueError("unexpected note style")
        elif command == 2:
            octave = read(2)
        elif command == 1:
            pitch, length, modifier = read(4), read(3), read(2)
            if not (1 <= pitch <= 12 and 3 <= length <= 5 and modifier == 0):
                raise ValueError("unexpected note")
            note = 48 + octave * 12 + pitch - 1
            ticks = 96 >> length
            track.extend((0, 0x90, note, 100, ticks, 0x80, note, 0))
        else:
            raise ValueError(f"unexpected ringtone command {command}")
    track.extend(b"\x00\xff\x2f\x00")
    return (
        b"MThd"
        + struct.pack(">IHHH", 6, 0, 1, 24)
        + b"MTrk"
        + struct.pack(">I", len(track))
        + track
    )


with zipfile.ZipFile(sys.argv[1]) as source, zipfile.ZipFile(sys.argv[2], "w") as out:
    for entry in source.infolist():
        # Use the runtime's Nokia APIs in place of the JAR's bundled phone shims.
        if entry.filename.startswith(("com/nokia/mid/sound/", "com/nokia/mid/ui/")):
            continue
        data = source.read(entry)
        if entry.filename == "icons/objects_nm.png":
            # The game composites these opaque 12x12 tiles directly onto the sky.
            command = [os.environ.get("MAGICK", "magick"), "png:-"]
            for x, y in ((0, 4), (3, 4), (3, 3), (1, 3)):
                command.extend(
                    [
                        "-region",
                        f"12x12+{12 * x}+{12 * y}",
                        "-fill",
                        "#b0e0f0",
                        "-opaque",
                        "#a2d3e3",
                        "+region",
                    ]
                )
            data = subprocess.run(
                [*command, "-strip", "PNG32:-"],
                input=data,
                stdout=subprocess.PIPE,
                check=True,
            ).stdout
        out.writestr(entry, data)
        if entry.filename.endswith(".ott"):
            out.writestr(entry.filename + ".mid", midi(data))
