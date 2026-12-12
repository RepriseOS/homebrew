import struct
import sys
import tempfile
import unittest
import zipfile
import zlib
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import graphics_pack


def chunk(tag, data):
    return (
        struct.pack(">I", len(data))
        + tag
        + data
        + struct.pack(">I", zlib.crc32(tag + data))
    )


def fixture(alpha):
    header = struct.pack(">IIBBBBB", 16, 16, 8, 3, 0, 0, 0)
    palette = bytes.fromhex("ff0000 00ff00 0000ff ffffff")
    rows = (b"\x00" + bytes(range(4)) * 4) * 16
    return (
        b"\x89PNG\r\n\x1a\n"
        + chunk(b"IHDR", header)
        + chunk(b"PLTE", palette)
        + chunk(b"tRNS", alpha)
        + chunk(b"IDAT", zlib.compress(rows))
        + chunk(b"IEND", b"")
    )


class GraphicsPackTest(unittest.TestCase):
    def test_sun_images(self):
        for alpha in (bytes([0, 64, 128, 255]), bytes([255] * 4)):
            with self.subTest(alpha=alpha):
                mask = alpha * 64 if min(alpha) < 255 else b""
                header = struct.pack("<4sIII", b"\x89SUN", 16, 16, bool(mask))
                pixels = struct.pack("<4H", 0xF800, 0x07E0, 0x001F, 0xFFFF) * 64
                self.assertEqual(
                    graphics_pack.raw_image(fixture(alpha)), header + pixels + mask
                )

    def test_only_named_png_resources(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            jar = root / "game.jar"
            with zipfile.ZipFile(jar, "w") as archive:
                archive.writestr("icon.png", fixture(b"\x00"))
                archive.writestr("res/a.png", fixture(b"\x00"))
                archive.writestr("res/b.png", b"custom sprite data")
                archive.writestr("res/truncated.png", fixture(b"\x00")[:33])
            self.assertEqual(graphics_pack.build(jar, root, root, "icon.png"), [])
            with zipfile.ZipFile(jar, "a") as archive:
                archive.writestr(
                    "Game.class",
                    b"(Ljava/lang/String;)Ljavax/microedition/lcdui/Image;",
                )
            self.assertEqual(
                graphics_pack.build(jar, root, root, "icon.png"), ["graphics.pak"]
            )
            raw = graphics_pack.raw_image(fixture(b"\x00"))
            self.assertEqual((root / "graphics.pak").read_bytes(), raw)
            self.assertIn(
                f'{{"/res/a.png", 0, {len(raw)},',
                (root / "graphics_index.h").read_text(),
            )

    def test_failed_decode_leaves_original_jar_and_clears_stale_cache(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            jar = root / "game.jar"
            with zipfile.ZipFile(jar, "w") as archive:
                archive.writestr(
                    "Game.class",
                    b"(Ljava/lang/String;)Ljavax/microedition/lcdui/Image;",
                )
                archive.writestr("sprite.png", fixture(b"\x00")[:33])
            original = jar.read_bytes()
            (root / "graphics.pak").write_bytes(b"old")
            (root / "graphics_index.h").write_text("old")
            self.assertEqual(graphics_pack.build(jar, root, root, "icon.png"), [])
            self.assertEqual(jar.read_bytes(), original)
            self.assertFalse((root / "graphics.pak").exists())
            self.assertEqual((root / "graphics_index.h").read_text().strip(), "")


if __name__ == "__main__":
    unittest.main()
