"""Build an independently installable phoneME edition from the handset game."""

import argparse
import os
import subprocess
import sys
import tempfile
import zipfile
from pathlib import Path

import graphics_pack
import prepare_game
import resource_pack

PORT = Path(__file__).resolve().parent
GAMES = PORT.parents[1]
GAMES_INFO = {
    "block-breaker-deluxe-2": ("Block Breaker Deluxe 2", "0.1"),
    "bounce": ("Bounce", "0.2"),
    "crazy-penguin-catapult": ("Crazy Penguin Catapult", "0.1"),
    "diamond-rush": ("Diamond Rush", "0.1"),
    "gangstar-crime-city": ("Gangstar: Crime City", "0.1"),
    "god-of-war-betrayal": ("God of War: Betrayal", "0.1"),
    "gravity-defied": ("Gravity Defied", "0.8"),
    "plants-vs-zombies": ("Plants vs. Zombies", "0.1"),
    "pyramid-bloxx": ("Pyramid Bloxx", "0.1"),
    "sonic-unleashed": ("Sonic Unleashed", "0.1"),
    "tower-bloxx": ("Tower Bloxx", "0.1"),
    "worms-2007": ("Worms 2007", "0.1"),
}


def link(target, location):
    if location.is_symlink():
        if location.resolve() == target.resolve():
            return
        location.unlink()
    location.symlink_to(target)


def configure(path, value):
    if not path.exists() or path.read_text() != value:
        path.write_text(value)


def build(game, profile, release, java_heap_kib=None):
    if profile and release:
        raise ValueError("Timing is available for local builds only")
    folder = GAMES / game
    subprocess.run(
        [
            sys.executable,
            GAMES / "doom/setup.py",
            "--newlib-only",
            "--jobs",
            "8",
            "--cross-prefix",
            os.environ["CROSS_COMPILE"],
        ],
        check=True,
    )
    subprocess.run(["make", "inputs"], cwd=folder, check=True)
    jar = folder / "vendor" / ("gdtr.jar" if game == "gravity-defied" else "game.jar")

    name, version = GAMES_INFO[game]
    package_id = game
    if profile:
        package_id += "-timing"
        name += " Timing"
    output = folder / "build" / ("phoneme-timing" if profile else "phoneme")
    assets = output / "assets"
    assets.mkdir(parents=True, exist_ok=True)
    sound = game != "gravity-defied"
    configure(output / "settings.txt", f"sound={int(sound)}\nprofile={int(profile)}\n")
    core = PORT / "build/core"
    for filename in ("appdb", "lib", "COPYING.phoneME"):
        link(core / filename, assets / filename)
    link(Path(os.environ["SDK"]) / "LICENSE-MIT", assets / "COPYING.EAPP-SDK")
    link(GAMES / "doom/vendor/newlib/COPYING.NEWLIB", assets / "COPYING.NEWLIB")
    external = resource_pack.build(core, assets, output, sound)
    link(PORT.parent / "LICENSE-MIT", assets / "COPYING.PORT")
    external.append("COPYING.PORT")
    prepared = output / "game.jar"
    prepare_game.build(game, jar, prepared, profile=profile)
    jar = prepared
    jar_link = assets / "game.jar"
    link(jar, jar_link)

    if sound:
        subprocess.run(["make", "-C", PORT, core / "render-midi"], check=True)
        subprocess.run(
            [
                "docker",
                "run",
                "--rm",
                "--user",
                f"{os.getuid()}:{os.getgid()}",
                "--platform",
                "linux/amd64",
                "--entrypoint",
                "python3",
                "-v",
                f"{PORT}/audio:/audio:ro",
                "-v",
                f"{core}:/core:ro",
                "-v",
                f"{jar.resolve()}:/game.jar:ro",
                "-v",
                f"{assets}:/assets",
                "reprise-phoneme-core",
                "/audio/pack.py",
                "/game.jar",
                "/core/lib/soundbank.sf2",
                "/core/render-midi",
                "/assets/music.pcm",
                *(["--linear-volume"] if game == "sonic-unleashed" else []),
            ],
            check=True,
        )

    with zipfile.ZipFile(jar) as archive:
        manifest = (
            archive.read("META-INF/MANIFEST.MF").decode("latin1").replace("\r\n ", "")
        )
    fields = dict(line.split(":", 1) for line in manifest.splitlines() if ":" in line)
    icon = fields.get("MIDlet-Icon") or fields["MIDlet-1"].split(",")[1]
    external.extend(graphics_pack.build(jar, assets, output, icon.strip().lstrip("/")))
    midlet = fields["MIDlet-1"].split(",")[-1].strip()
    if not midlet or len(midlet.encode()) >= 128:
        raise ValueError(f"Invalid MIDlet-1 in {jar}")
    configure(assets / "midlet.txt", midlet)
    heap = (
        "8"
        if game in ("sonic-unleashed", "plants-vs-zombies", "god-of-war-betrayal")
        else "3"
    )
    if java_heap_kib is not None:
        if not 1024 <= java_heap_kib <= 256 * 1024:
            raise ValueError("Java heap size must be between 1024 and 262144 KiB")
        heap = f"{java_heap_kib}K"
    configure(assets / "heap.txt", heap)
    subprocess.run(
        [sys.executable, GAMES / "j2me/tools/icon.py", jar, assets / "icon.png"],
        check=True,
    )

    command = [
        "make",
        "-j8",
        "-f",
        PORT / "platform.mk",
        f"PORT={PORT}",
        f"OUT={output}",
        f"ID={package_id}",
        f"NAME={name}",
        f"VERSION={version}",
        f"PROFILE={int(profile)}",
        f"SOUND={int(sound)}",
        "EXTERNAL_RESOURCES=" + " ".join(external),
    ]
    if release:
        archive = folder / "build/release" / f"{package_id}.zip"
        archive.parent.mkdir(parents=True, exist_ok=True)
        with tempfile.TemporaryDirectory(dir=archive.parent) as temp:
            subprocess.run(
                [*command, f"RELEASE_OUT={temp}", "release"], cwd=assets, check=True
            )
            (Path(temp) / archive.name).replace(archive)
        print(archive)
    else:
        subprocess.run([*command, "all"], cwd=assets, check=True)
        print(output / package_id)


if __name__ == "__main__":
    args = argparse.ArgumentParser(description=__doc__)
    args.add_argument("game", choices=GAMES_INFO)
    args.add_argument("action", choices=("all", "release"))
    args.add_argument("--profile", choices=("0", "1"), default="0")
    args.add_argument(
        "--java-heap-kib",
        type=int,
        help="cap the Java heap for a device-matched replay",
    )
    options = args.parse_args()
    build(
        options.game,
        options.profile == "1",
        options.action == "release",
        options.java_heap_kib,
    )
