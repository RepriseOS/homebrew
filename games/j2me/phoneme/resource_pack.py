"""Pack the phoneME installation tree and compile its path index into midp.emod."""

import json
import tempfile
from pathlib import Path


def fnv1a32(data):
    checksum = 2166136261
    for byte in data:
        checksum = ((checksum ^ byte) * 16777619) & 0xFFFFFFFF
    return checksum


def write_if_changed(path, data):
    if path.exists() and path.read_bytes() == data:
        return
    with tempfile.NamedTemporaryFile(dir=path.parent, delete=False) as out:
        out.write(data)
    Path(out.name).replace(path)


def build(core, assets, output, sound):
    contents = bytearray()
    entries = []
    external = []
    names = set()
    for folder in ("appdb", "lib"):
        root = core / folder
        if not root.is_dir():
            raise FileNotFoundError(root)
        for file in sorted(root.rglob("*")):
            relative = file.relative_to(root)
            if not file.is_file() or any(p.startswith(".") for p in relative.parts):
                continue
            path = f"{folder}/{relative.as_posix()}"
            if len(path.encode()) >= 256:
                raise ValueError(f"phoneME path too long: {path}")
            if path.lower() in names:
                raise ValueError(f"Duplicate phoneME path on FAT: {path}")
            names.add(path.lower())
            if folder == "lib" and (
                file.name == "soundbank.sf2" or file.name.startswith("LICENSE.")
            ):
                if not sound:
                    continue
                external.append(path)
                offset = -1
                size = file.stat().st_size
            else:
                offset = len(contents)
                data = file.read_bytes()
                contents.extend(data)
                size = len(data)
            entries.append(f"    {{{json.dumps(path)}, {offset}, {size}}},")

    index = [
        f"#define RESOURCE_BYTES {len(contents)}",
        f"#define RESOURCE_CHECKSUM 0x{fnv1a32(contents):08x}u",
        "static const struct phone_resource resources[] = {",
        *entries,
        "};",
    ]
    write_if_changed(assets / "resources.pak", contents)
    write_if_changed(output / "resource_index.h", ("\n".join(index) + "\n").encode())
    return external
