import re
import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import resource_pack


class ResourcePackTest(unittest.TestCase):
    def test_packed_offsets_and_standalone_files(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            files = {
                "lib/skin/choice.png": b"skin",
                "lib/empty": b"",
                "appdb/default": b"seed",
                "lib/soundbank.sf2": b"bank",
                "lib/LICENSE.bank": b"license",
            }
            for name, data in files.items():
                file = root / name
                file.parent.mkdir(parents=True, exist_ok=True)
                file.write_bytes(data)
            for sound in (True, False):
                external = resource_pack.build(root, root, root, sound)
                index = (root / "resource_index.h").read_text()
                pack = (root / "resources.pak").read_bytes()
                self.assertEqual(pack, b"seedskin")
                self.assertIn("#define RESOURCE_CHECKSUM 0x47a93e5du", index)
                entries = re.findall(r'\{"([^"]+)", (-?\d+), (\d+)\}', index)
                standalone = {"lib/soundbank.sf2", "lib/LICENSE.bank"}
                self.assertEqual(set(external), standalone if sound else set())
                names = {path for path, _, _ in entries}
                self.assertEqual(
                    names, set(files) if sound else set(files) - standalone
                )
                for path, offset, size in entries:
                    self.assertEqual(int(size), len(files[path]))
                    if path in standalone:
                        self.assertEqual(int(offset), -1)
                    else:
                        self.assertEqual(
                            pack[int(offset) : int(offset) + int(size)], files[path]
                        )


if __name__ == "__main__":
    unittest.main()
