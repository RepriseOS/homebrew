"""Build the installable ZIP of a first-party game or app for a release tag."""

import argparse
import os
import plistlib
import subprocess
import sys
import zipfile

from catalog import FIRST_PARTY, ROOT, VERSION, sources


def build(tag):
    for entry in sources():
        if entry["repo"] != FIRST_PARTY or entry["distribution"] != "package":
            continue
        prefix = entry["tag_prefix"]
        if tag.startswith(prefix) and VERSION.fullmatch(tag[len(prefix) :]):
            break
    else:
        raise ValueError(f"No packaged first-party game or app matches {tag}")

    port = ROOT / entry["path"]
    if port == ROOT / "games/doom":
        subprocess.run(
            [sys.executable, port / "setup.py", "--jobs", "8", "--freedoom-only"],
            check=True,
        )
    subprocess.run(["make", "-j8", "release", "PROFILE=0"], cwd=port, check=True)

    package_id = entry["id"]
    folder = "Apps" if entry["kind"] == "app" else "Games"
    asset = port / "build/release" / f"{package_id}.zip"
    with zipfile.ZipFile(asset) as archive:
        manifest = plistlib.loads(
            archive.read(f"Reprise/{folder}/{package_id}/Manifest.plist")
        )
        if manifest["GUID"] != package_id or tag != prefix + manifest["Version"]:
            raise ValueError(
                f"{asset.name} has an ID or version that does not match {tag}"
            )
        bad_file = archive.testzip()
        if bad_file:
            raise ValueError(f"Corrupt file in {asset.name}: {bad_file}")
    return asset.relative_to(ROOT)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("tag", help="package folder and version, e.g. bounce/v0.1")
    args = parser.parse_args()
    asset = build(args.tag)
    print(asset)
    if "GITHUB_OUTPUT" in os.environ:
        with open(os.environ["GITHUB_OUTPUT"], "a") as out:
            print(f"asset={asset}", file=out)
