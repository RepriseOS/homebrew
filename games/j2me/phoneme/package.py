"""Build an independently installable phoneME edition from the handset game."""

import argparse
import json
import os
import subprocess
import sys
import tempfile
import tomllib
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


# Who made the handset game.
GAME_CREDITS = {
    "block-breaker-deluxe-2": "Original mobile game by Gameloft.",
    "bounce": "Original mobile game by Nokia.",
    "crazy-penguin-catapult": "Original mobile game by Digital Chocolate.",
    "diamond-rush": "Original mobile game by Gameloft.",
    "gangstar-crime-city": "Original mobile game by Gameloft.",
    "god-of-war-betrayal": "God of War by Sony Interactive Entertainment. Mobile edition by Javaground and Sony Online Entertainment Los Angeles, with graphics by WayForward Technologies. Published by Sony Pictures Mobile.",
    "gravity-defied": "Original game by Codebrew Software. Based on the Gravity Defied GDTR edition (gdtr.net/handbook/tools/).",
    "plants-vs-zombies": "Original game by PopCap Games. Mobile edition published by Electronic Arts.",
    "pyramid-bloxx": "Original mobile game by Digital Chocolate.",
    "sonic-unleashed": "Sonic by SEGA. Mobile edition by Gameloft.",
    "tower-bloxx": "Original mobile game by Digital Chocolate.",
    "worms-2007": "Mobile edition by Rockpool Games, published by THQ Wireless.",
}


def contributors_of(game):
    """The game's list from tools/contributors.py."""
    path = GAMES / game / "contributors.toml"
    if not path.exists():
        return []
    with open(path, "rb") as file:
        return tomllib.load(file).get("contributors", [])


def package_credits(game, sound):
    paragraphs = [
        "GPL-2.0-only applies to the phoneME runtime.",
        "The source for the iPod platform and phoneME patches is in"
        f" {HOMEBREW_URL}, games/j2me/phoneme. For release builds, use the"
        " source archive attached to the matching game release.",
        "game.jar contains the handset game. Its code, artwork and audio retain"
        " their original rights.",
        "The C library is newlib 4.5.0.20241231 (sourceware.org/newlib)."
        " COPYING.NEWLIB contains its copyright notices and licence texts.",
    ]
    if GAME_CREDITS[game]:
        paragraphs.append(GAME_CREDITS[game])

    package = {
        "copyright": ["RepriseOS contributors"],
        "contributors": contributors_of(game),
        "license": "GPL-2.0-only",
        "notice": "\n\n".join(paragraphs),
    }
    parts = [
        {
            "name": "RepriseOS Java ME ports",
            "source": f"{HOMEBREW_URL}, games/j2me/phoneme and games/{game}",
            "used_for": "original iPod platform C code, Java helpers and game patches",
            "license": "MIT",
            "license_file": str(PORT.parent / "LICENSE-MIT"),
            "notice": "COPYING.PORT contains the shared MIT terms. Upstream code and patch context retain their own terms.",
        },
        {
            "name": "phoneME",
            "source": f"{PHONEME_URL} at {phoneme_rev()}",
            "used_for": "the Java ME runtime (CLDC VM and MIDP)",
            "license": "GPL-2.0-only",
            "copyright": ["1990-2007 Sun Microsystems, Inc."],
        },
        {
            "name": "Independent JPEG Group JPEG software",
            "used_for": "the runtime's JPEG support",
            "license": "IJG",
            "copyright": ["1991-1998 Thomas G. Lane"],
            "license_file": str(PORT / "COPYING.IJG"),
            "notice": "This software is based in part on the work of the Independent JPEG Group.",
        },
        {
            "name": "Eric Young's cryptographic software",
            "used_for": "the runtime's MD5, SHA-1 and MD2 code",
            "license": "LicenseRef-Original-SSLeay",
            "license_file": str(PORT / "COPYING.SSLeay"),
            "notice": "This product includes cryptographic software written by Eric Young (eay@cryptsoft.com).",
        },
    ]
    if sound:
        fork = f"{PHONEME_URL} at {phoneme_rev()}"
        parts.extend(
            [
                {
                    "name": "TinySoundFont",
                    "by": "Bernhard Schelling",
                    "source": f"{fork}, runtime/midp/src/media-sdl/reference/native/tinysoundfont",
                    "used_for": "the audio engine's SoundFont player",
                    "license": "MIT",
                    "copyright": [
                        "2017-2023 Bernhard Schelling (Based on SFZero, Copyright (C) 2012 Steve Folta, https://github.com/stevefolta/SFZero)"
                    ],
                },
                {
                    "name": "minimp3",
                    "by": "lieff",
                    "source": "github.com/lieff/minimp3",
                    "used_for": "the audio engine's MP3 decoder",
                    "license": "CC0-1.0",
                },
                {
                    "name": "TimGM6mb SoundFont",
                    "by": "Tim Brechbill and David Bolton",
                    "source": "github.com/musescore/musescore-old, commit 90c33ef9d87b3f5ff92efd3b07d89eb455fb1fef",
                    "used_for": "the sound bank",
                    "license": "GPL-2.0-only",
                    "copyright": ["2004 Tim Brechbill", "2010 David Bolton"],
                    "notice": "Samples that Tim Brechbill did not create are public domain or GPL licensed.",
                },
                {
                    "name": "fdlibm",
                    "by": "Sun Microsystems, Inc.",
                    "source": "netlib.org/fdlibm",
                    "used_for": "the log and pow of the MLD synthesizer",
                    "license": "LicenseRef-fdlibm",
                    "license_file": str(PORT / "COPYING.fdlibm"),
                },
                {
                    "name": "SquirrelJME MA3Sampler",
                    "by": "SquirrelJME and Stephanie Gawroriski",
                    "source": f"{fork}, runtime/midp/src/media-sdl/reference/native/fkaudio/fka_mld.c",
                    "used_for": "the C port of the MLD synthesizer",
                    "license": "MPL-2.0",
                    "notice": "The MLD parser, player and MA-3 operator, note and channel code come from the Keitai Wiki Community Music Implementation by Guy Perfect. It is public domain (Unlicense).",
                },
            ]
        )
    if game == "plants-vs-zombies":
        parts.append(
            {
                "name": "Plants vs. Zombies iPod port code",
                "source": "github.com/RepriseOS/homebrew, games/plants-vs-zombies",
                "used_for": "the port code and patches",
                "license": "MIT",
                "license_file": str(GAMES / game / "LICENSE.port"),
            }
        )

    tables = [("[package]", package), *(("[[part]]", part) for part in parts)]
    blocks = []
    for header, fields in tables:
        assignments = [
            f"{key} = {json.dumps(value, ensure_ascii=False)}"
            for key, value in fields.items()
        ]
        blocks.append("\n".join([header, *assignments]))
    return "\n\n".join(blocks) + "\n"


def check_credits():
    sys.path.insert(0, os.environ["SDK"])
    from eapp_package import text_files

    with tempfile.TemporaryDirectory() as temp:
        path = Path(temp) / "credits.toml"
        for game, (name, _) in GAMES_INFO.items():
            configure(path, package_credits(game, game != "gravity-defied"))
            text_files(path, "game", name, HOMEBREW_URL)
            print(f"{game}: credits OK")


def write_credits(check_only):
    """Writes NOTICE and LICENSE into each Java ME game's folder, or lists the
    files that differ."""
    sys.path.insert(0, os.environ["SDK"])
    import credits

    stale = []
    with tempfile.TemporaryDirectory() as temp:
        path = Path(temp) / "credits.toml"
        for game, (name, _) in GAMES_INFO.items():
            configure(path, package_credits(game, game != "gravity-defied"))
            stale += credits.write_files(
                path,
                kind="game",
                name=name,
                repository=HOMEBREW_URL,
                out=GAMES / game,
                check_only=check_only,
            )
    for file in stale:
        print(("out of date: " if check_only else "wrote ") + file)
    return 1 if stale and check_only else 0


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
    for filename in ("appdb", "lib"):
        link(core / filename, assets / filename)
    configure(assets / "credits.toml", package_credits(game, sound))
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
        archive = folder / "build/release" / f"{package_id}.eapp"
        archive.parent.mkdir(parents=True, exist_ok=True)
        with tempfile.TemporaryDirectory(dir=archive.parent) as temp:
            subprocess.run(
                [*command, f"RELEASE_OUT={temp}", "release"], cwd=assets, check=True
            )
            for asset in (archive, archive.with_suffix(".zip")):
                (Path(temp) / asset.name).replace(asset)
        print(archive)
    else:
        subprocess.run([*command, "all"], cwd=assets, check=True)
        print(output / f"{package_id}.eapp")


if __name__ == "__main__":
    args = argparse.ArgumentParser(description=__doc__)
    args.add_argument("game", choices=GAMES_INFO, nargs="?")
    args.add_argument("action", choices=("all", "release"), nargs="?")
    args.add_argument(
        "--check-credits",
        action="store_true",
        help="check the credits of every Java ME game",
    )
    args.add_argument(
        "--write-credits",
        action="store_true",
        help="write NOTICE and LICENSE for every Java ME game",
    )
    args.add_argument(
        "--check-written-credits",
        action="store_true",
        help="fail when a Java ME game's NOTICE or LICENSE differs",
    )
    args.add_argument("--profile", choices=("0", "1"), default="0")
    args.add_argument(
        "--java-heap-kib",
        type=int,
        help="cap the Java heap for a device-matched replay",
    )
    options = args.parse_args()
    if options.check_credits:
        check_credits()
        sys.exit(0)
    if options.write_credits or options.check_written_credits:
        sys.exit(write_credits(options.check_written_credits))
    if options.game is None or options.action is None:
        args.error("specify a game and an action")
    build(
        options.game,
        options.profile == "1",
        options.action == "release",
        options.java_heap_kib,
    )
