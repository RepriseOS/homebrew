"""Prepare named PNGs for phoneME's little-endian SUN raw image cache."""

import json
import os
import struct
import subprocess
import zipfile

from resource_pack import fnv1a32, write_if_changed


def raw_image(png):
    if not png.startswith(b"\x89PNG\r\n\x1a\n") or len(png) < 33:
        return None
    width, height, depth, kind = struct.unpack_from(">IIBB", png, 16)
    if depth > 8 or kind not in (2, 3, 6) or not 256 <= width * height <= 32768:
        return None
    result = subprocess.run(
        [os.environ.get("MAGICK", "magick"), "png:-", "-depth", "8", "rgba:-"],
        input=png,
        capture_output=True,
        check=False,
    )
    # Uncached images still load through phoneME's original JAR resource path.
    if result.returncode or len(result.stdout) != width * height * 4:
        return None

    decoded = result.stdout
    alpha = decoded[3::4]
    if min(alpha) == 255:
        alpha = b""
    raw = bytearray(struct.pack("<4sIII", b"\x89SUN", width, height, bool(alpha)))
    for r, g, b, _ in struct.iter_unpack("4B", decoded):
        raw.extend(struct.pack("<H", (r >> 3) << 11 | (g >> 2) << 5 | (b >> 3)))
    raw.extend(alpha)
    return raw


def build(jar, assets, output, icon):
    contents = bytearray()
    entries = []
    with zipfile.ZipFile(jar) as archive:
        named = b"(Ljava/lang/String;)Ljavax/microedition/lcdui/Image;"
        if any(
            named in archive.read(n) for n in archive.namelist() if n.endswith(".class")
        ):
            for name in sorted(archive.namelist()):
                if name == icon:
                    continue
                path = "/" + name
                if (
                    not name.lower().endswith(".png")
                    or not path.isascii()
                    or len(path) > 128
                ):
                    continue
                raw = raw_image(archive.read(name))
                if raw is None:
                    continue
                entries.append(
                    f"    {{{json.dumps(path)}, {len(contents)}, {len(raw)}, 0x{fnv1a32(raw):08x}u}},"
                )
                contents.extend(raw)

    write_if_changed(output / "graphics_index.h", ("\n".join(entries) + "\n").encode())
    if not contents:
        (assets / "graphics.pak").unlink(missing_ok=True)
        return []
    write_if_changed(assets / "graphics.pak", contents)
    return ["graphics.pak"]
