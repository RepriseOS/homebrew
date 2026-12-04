"""Expand the handset's LZMA asset packs during packaging. The outer JAR still compresses them."""
import lzma
import struct
import sys
import zipfile


def unpack_asset(asset):
    if not asset or asset[0] < 127:
        return asset
    props = asset[1]
    size = int.from_bytes(asset[6:10], "little")
    decoder = lzma.LZMADecompressor(format=lzma.FORMAT_RAW, filters=[{
        "id": lzma.FILTER_LZMA1, "lc": props % 9, "lp": props // 9 % 5,
        "pb": props // 45, "dict_size": max(4096, size),
    }])
    payload = decoder.decompress(asset[14:], max_length=size)
    if len(payload) != size:
        raise ValueError("Incomplete packed asset")
    return bytes([asset[0] - 127]) + payload


def read_pack(jar, name):
    first = jar.read(name)
    total, parts = struct.unpack_from("<HH", first)
    starts = list(struct.unpack_from(f"<{parts}H", first, 4)) + [total]
    for part in range(parts):
        data = first if part == 0 else jar.read(f"{name}.{part}")
        header = 4 + 2 * parts if part == 0 else 0
        count = starts[part + 1] - starts[part]
        offsets = struct.unpack_from(f"<{count + 1}I", data, header)
        if offsets[0] != header + 4 * len(offsets) or offsets[-1] != len(data):
            raise ValueError(f"Bad offsets in {name}, part {part}")
        for lo, hi in zip(offsets, offsets[1:]):
            yield unpack_asset(data[lo:hi])


def write_pack(jar, name, assets):
    # The handset opens a whole part as a ByteArrayInputStream. Bound its live
    # size even after expansion; a single large asset occupies its own part.
    parts = [[]]
    starts = [0]
    size = 0
    for index, asset in enumerate(assets):
        if parts[-1] and size + len(asset) > 128 * 1024:
            parts.append([])
            starts.append(index)
            size = 0
        parts[-1].append(asset)
        size += len(asset)
    header = struct.pack(f"<HH{len(parts)}H", len(assets), len(parts), *starts)
    for index, group in enumerate(parts):
        prefix = header if index == 0 else b""
        offsets = [len(prefix) + 4 * (len(group) + 1)]
        for asset in group:
            offsets.append(offsets[-1] + len(asset))
        table = struct.pack(f"<{len(offsets)}I", *offsets)
        jar.writestr(name if index == 0 else f"{name}.{index}", prefix + table + b"".join(group))


def main(source, target):
    packs = {str(i) for i in range(1, 23)} | {"EN"}
    with zipfile.ZipFile(source) as src, zipfile.ZipFile(target, "w", zipfile.ZIP_DEFLATED) as out:
        for info in src.infolist():
            if info.filename in packs:
                write_pack(out, info.filename, list(read_pack(src, info.filename)))
            elif info.filename.partition(".")[0] not in packs:
                out.writestr(info, src.read(info))


if __name__ == "__main__":
    main(*sys.argv[1:])
