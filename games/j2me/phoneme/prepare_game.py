"""Apply the catalog's iPod controls and handset resource fixes to a phoneME JAR."""

import os
import re
import shutil
import subprocess
import sys
import tempfile
import zipfile
from pathlib import Path

PORT = Path(__file__).resolve().parent
GAMES = PORT.parents[1]
HELPERS = {
    "sonic-unleashed": (("RepriseSonic.java",), ("RepriseSonic",)),
    "diamond-rush": ((), ("reprise/FrameClock",)),
    "bounce": (("BounceTone.java",), ("BounceTone",)),
    "gravity-defied": (
        ("MenuBack.java", "reprise/RaceClock.java"),
        ("MenuBack", "reprise/RaceClock"),
    ),
    "plants-vs-zombies": (
        ("WheelControls.java", "LawnWheel.java", "E71.java"),
        ("WheelControls", "LawnWheel", "reprise/FrameClock"),
    ),
    "worms-2007": (("Coral/FramePacer.java",), ("Coral/FramePacer",)),
}


def build(game, source, target, profile=False):
    folder = GAMES / game
    patches = sorted((folder / "patches").glob("*.patch"))
    bounce_trace = game == "bounce" and profile
    if bounce_trace:
        patches.append(folder / "patches/diagnostics/level-trace.patch")
    names = sorted(
        {
            line[6:-2]
            for patch in patches
            for line in patch.read_text().splitlines()
            if line.startswith("--- a/") and line.endswith(".j")
        }
    )
    scripts, helpers = HELPERS.get(game, ((), ()))
    if bounce_trace:
        scripts = (*scripts, "LevelTrace.java")
        helpers = (*helpers, "com/nokia/mid/appl/boun/LevelTrace")
    if not patches and not helpers:
        shutil.copyfile(source, target)
        return
    polled_wheel = game in ("diamond-rush", "worms-2007")
    if polled_wheel:
        helpers = (*helpers, "reprise/WheelSteps")
    tool = GAMES / "j2me/build/krak2"
    subprocess.run(["make", "-C", GAMES / "j2me", "build/krak2"], check=True)
    with tempfile.TemporaryDirectory(dir=target.parent) as temp:
        work = Path(temp)
        with zipfile.ZipFile(source) as jar:
            for name in names:
                file = work / (name + ".class")
                file.parent.mkdir(parents=True, exist_ok=True)
                file.write_bytes(jar.read(name + ".class"))
                subprocess.run(
                    [tool, "dis", "-r", "--out", file.with_suffix(".j"), file],
                    check=True,
                )
        for patch in patches:
            subprocess.run(
                ["patch", "-fs", "-F", "0", "-p1", "-i", patch], cwd=work, check=True
            )
        for name in names:
            subprocess.run(
                [tool, "asm", "--out", work / (name + ".class"), work / (name + ".j")],
                check=True,
            )

        docker = [
            "docker",
            "run",
            "--rm",
            "--user",
            f"{os.getuid()}:{os.getgid()}",
            "--platform",
            "linux/amd64",
            "--entrypoint",
            "sh",
            "-v",
            f"{folder}:/game:ro",
            "-v",
            f"{PORT}/build/core:/core:ro",
            "-v",
            f"{work}:/classes",
            "-w",
            "/classes",
            "reprise-phoneme-core",
            "-ec",
        ]
        boot = "/core/midp-classes.zip:/core/cldc-classes.zip"
        classpath = f".:/game/{source.relative_to(folder)}:{boot}"
        if helpers:
            (work / "helpers").mkdir()
            sources = ["/game/java/" + script for script in scripts]
            for helper in ("WheelSteps", "FrameClock"):
                if "reprise/" + helper in helpers:
                    filename = helper + ".java"
                    (work / filename).write_bytes(
                        (PORT / "java" / filename).read_bytes()
                    )
                    sources.append(filename)
            subprocess.run(
                [
                    *docker,
                    f'exec /opt/jdk7/bin/javac -source 1.3 -target 1.1 -bootclasspath {boot} -classpath {classpath} -d helpers "$@"',
                    "javac",
                    *sources,
                ],
                check=True,
            )
            for helper in helpers:
                filename = Path(helper + ".class")
                (work / filename).parent.mkdir(parents=True, exist_ok=True)
                (work / "helpers" / filename).replace(work / filename)
        classes = names + list(helpers)
        subprocess.run(
            [
                *docker,
                'classpath=$1; shift; exec /source/runtime/cldc/build/share/bin/linux_i386/preverify -classpath "$classpath" -d verified "$@"',
                "preverify",
                classpath,
                *[n.replace("/", ".") for n in classes],
            ],
            check=True,
        )
        resource = source
        if game in ("bounce", "sonic-unleashed"):
            resource = work / "resources.jar"
            subprocess.run(
                [sys.executable, folder / "prepare.py", source, resource], check=True
            )
        result = work / "prepared.jar"
        with (
            zipfile.ZipFile(resource) as jar,
            zipfile.ZipFile(result, "w", zipfile.ZIP_DEFLATED) as out,
        ):
            new = {n + ".class" for n in classes}
            store_classes = game in ("bounce", "plants-vs-zombies", "sonic-unleashed")
            for entry in jar.infolist():
                if entry.filename not in new:
                    data = jar.read(entry)
                    pack = entry.filename.split(".", 1)[0]
                    if (
                        (game == "sonic-unleashed" and (pack.isdigit() or pack == "EN"))
                        or (
                            game == "plants-vs-zombies"
                            and re.fullmatch(r"re|i[0-9]+", entry.filename)
                        )
                        or (store_classes and entry.filename.endswith(".class"))
                        or (game == "bounce" and entry.filename.startswith("levels/"))
                    ):
                        entry.compress_type = zipfile.ZIP_STORED
                    out.writestr(entry, data)
            for name in sorted(new):
                compression = (
                    zipfile.ZIP_STORED if store_classes else zipfile.ZIP_DEFLATED
                )
                out.write(work / "verified" / name, name, compress_type=compression)
        result.replace(target)
