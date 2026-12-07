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
PHONEME_URL = "https://github.com/slrmoon/j2me-funkey-rgnano"
HOMEBREW_URL = "https://github.com/RepriseOS/homebrew"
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


def phoneme_rev():
    """The phoneME revision the Dockerfile builds."""
    for line in (PORT / "Dockerfile").read_text().splitlines():
        if line.startswith("ARG PHONEME_REV="):
            return line.split("=", 1)[1].strip()
    raise ValueError("Dockerfile names no PHONEME_REV")


def notice(game, version, sound):
    """The NOTICE of a package: where the runtime's source is and what it includes."""
    text = (
        "This package runs the game on phoneME, the Java ME runtime (CLDC VM and\n"
        "MIDP), under GPL-2.0-only. COPYING.phoneME holds the licence.\n\n"
        f"The runtime is built from {PHONEME_URL}\n"
        f"at revision {phoneme_rev()}.\n"
        f"The patch and the iPod platform code are in {HOMEBREW_URL}\n"
        f"at tag {game}/v{version}, in games/j2me/phoneme.\n\n"
        "The runtime includes the Independent JPEG Group's JPEG software.\n"
        "This software is based in part on the work of the Independent JPEG\n"
        "Group. COPYING.IJG holds its terms.\n\n"
        "This product includes cryptographic software written by Eric Young\n"
        "(eay@cryptsoft.com): the MD5, SHA-1 and MD2 code of the runtime.\n"
        "COPYING.SSLeay holds its notice.\n"
    )
    if sound:
        text += (
            "\nThe audio engine includes TinySoundFont (lib/LICENSE.TinySoundFont),\n"
            "minimp3 (lib/LICENSE.minimp3) and the TimGM6mb sound bank\n"
            "(lib/LICENSE.TimGM6mb). Its MLD synthesizer includes a C port of\n"
            "SquirrelJME's MA3Sampler under MPL-2.0 (lib/LICENSE.MPL-2.0). The\n"
            "source is runtime/midp/src/media-sdl/reference/native/fkaudio/fka_mld.c\n"
            "at the phoneME revision above. Its log and pow follow fdlibm 5.3 by Sun\n"
            "Microsystems, whose notice that file keeps.\n"
        )
    return text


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
    for filename in ("COPYING.IJG", "COPYING.SSLeay"):
        link(PORT / filename, assets / filename)
    configure(assets / "NOTICE", notice(game, version, sound))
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
