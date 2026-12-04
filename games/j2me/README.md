# Java ME runtime

Shared Nano Java patches, click-wheel input, graphics, sound, and save handling for the Java ME ports. Each game keeps its own controls and bytecode patches.

After running `python3 games/doom/setup.py --jobs 8 --newlib-only`, run `make -C games/j2me ports -j8` from the repository root to build the six handset ports. Build Gravity Defied separately with `make -C games/gravity-defied -j8`. A single port also builds with `make -C games/<game> -j8`. Use the `release` target for an installable ZIP in `build/release/`. Unpacked games are written to each game’s `build/<id>/` folder.

The builds use Java, Cargo, ImageMagick (set `MAGICK=convert` for version 6), zip, and unzip. Worms also uses FFmpeg. Each game checks its handset JAR against a pinned SHA-256. Saves live in `/Reprise/Data/Games/gamedata_RW/<id>/`; copy the whole folder to back them up.
