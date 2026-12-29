"""Build the .eapp and legacy ZIP of a first-party game or app for a release tag."""

import argparse
import os
import plistlib
import subprocess
import sys
import zipfile
from concurrent.futures import ThreadPoolExecutor

from catalog import FIRST_PARTY, ROOT, VERSION, sources


def check_all():
    """Exercise each catalog package with the version in its build recipe."""
    sys.path.insert(0, str(ROOT / "games/j2me/phoneme"))
    from package import GAMES_INFO

    native = []
    java = []
    for entry in sources():
        if entry["repo"] != FIRST_PARTY or entry["distribution"] != "package":
            continue
        port = ROOT / entry["path"]
        if port.name in GAMES_INFO:
            java.append(entry["tag_prefix"] + GAMES_INFO[port.name][1])
            continue
        version = next(
            line.removeprefix("VERSION :=").strip()
            for line in (port / "Makefile").read_text().splitlines()
            if line.startswith("VERSION :=")
        )
        native.append(entry["tag_prefix"] + version)

    # Doom and phoneME share Newlib. Prepare it once before either build starts.
    if java:
        subprocess.run(
            [
                sys.executable,
                ROOT / "games/doom/setup.py",
                "--newlib-only",
                "--jobs",
                "8",
            ],
            check=True,
        )

    # Java ports share the phoneME core and must run in order.
    def check_packages(tags):
        for tag in tags:
            print(build(tag, jobs=4), flush=True)

    with ThreadPoolExecutor(max_workers=2) as pool:
        list(pool.map(check_packages, (native, java)))


def build(tag, jobs=8):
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
            [sys.executable, port / "setup.py", "--jobs", str(jobs), "--freedoom-only"],
            check=True,
        )
    subprocess.run(["make", f"-j{jobs}", "release", "PROFILE=0"], cwd=port, check=True)

    package_id = entry["id"]
    asset = port / "build/release" / f"{package_id}.eapp"
    with zipfile.ZipFile(asset) as archive:
        manifest = plistlib.loads(archive.read("Manifest.plist"))
        if manifest["GUID"] != package_id or tag != prefix + manifest["Version"]:
            raise ValueError(
                f"{asset.name} has an ID or version that does not match {tag}"
            )
        for info in archive.infolist():
            if info.compress_type != zipfile.ZIP_STORED:
                raise ValueError(f"Compressed file in {asset.name}: {info.filename}")
        bad_file = archive.testzip()
        if bad_file:
            raise ValueError(f"Corrupt file in {asset.name}: {bad_file}")
    legacy = asset.with_suffix(".zip")
    folder = "Apps" if entry["kind"] == "app" else "Games"
    prefix = f"Reprise/{folder}/{package_id}/"
    with zipfile.ZipFile(legacy) as archive:
        old = plistlib.loads(archive.read(prefix + "Manifest.plist"))
        if (old["GUID"], old["Version"]) != (package_id, manifest["Version"]):
            raise ValueError(f"{legacy.name} has the wrong identity")
        expected = {prefix + f["Path"]: f["Size"] for f in old["Files"]}
        actual = {
            f.filename: f.file_size
            for f in archive.infolist()
            if not f.is_dir() and f.filename != prefix + "Manifest.plist"
        }
        if actual != expected or archive.testzip():
            raise ValueError(f"Bad legacy package {legacy.name}")
    return asset.relative_to(ROOT)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    target = parser.add_mutually_exclusive_group(required=True)
    target.add_argument("--check-all", action="store_true")
    target.add_argument(
        "tag", nargs="?", help="package folder and version, e.g. bounce/v0.1"
    )
    args = parser.parse_args()
    if args.check_all:
        check_all()
        sys.exit(0)
    asset = build(args.tag)
    print(asset)
    if "GITHUB_OUTPUT" in os.environ:
        with open(os.environ["GITHUB_OUTPUT"], "a") as out:
            print(f"asset={asset}", file=out)
            print(f"legacy={asset.with_suffix('.zip')}", file=out)
