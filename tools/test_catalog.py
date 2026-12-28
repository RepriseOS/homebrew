import unittest

from catalog import FIRST_PARTY, packages


def release(version, *formats):
    return {
        "tag_name": f"dice/v{version}",
        "html_url": f"https://example.org/dice/v{version}",
        "assets": [
            {
                "name": f"dice.{suffix}",
                "browser_download_url": f"https://example.org/{version}/dice.{suffix}",
                "size": 20,
                "digest": "sha256:" + "a" * 64,
            }
            for suffix in formats
        ],
    }


class PackageTests(unittest.TestCase):
    source = {
        "id": "dice",
        "distribution": "package",
        "path": "apps/dice",
        "repo": FIRST_PARTY,
        "tag_prefix": "dice/v",
    }

    def test_latest_by_format_keeps_legacy_url(self):
        releases = [
            release("1.10", "eapp"),
            release("1.2", "zip", "eapp"),
            release("1.0", "zip"),
        ]
        entry = packages(self.source, releases)
        self.assertEqual(entry["version"], "1.2")
        self.assertTrue(entry["package"]["url"].endswith("/1.2/dice.zip"))
        self.assertEqual(entry["eapp"]["version"], "1.10")
        self.assertTrue(entry["eapp"]["package"]["url"].endswith("/1.10/dice.eapp"))

    def test_single_format_releases(self):
        file = packages(self.source, [release("1.0", "eapp")])
        self.assertIsNone(file["package"])
        self.assertEqual(file["eapp"]["version"], "1.0")
        folder = packages(self.source, [release("1.0", "zip")])
        self.assertNotIn("eapp", folder)

    def test_both_formats_require_a_digest(self):
        for index in (0, 1):
            both = release("1.0", "zip", "eapp")
            both["assets"][index]["digest"] = None
            with self.assertRaisesRegex(ValueError, "SHA-256"):
                packages(self.source, [both])
