# Java ME games

All seven games use [phoneME](https://github.com/slrmoon/j2me-funkey-rgnano). Each build verifies the original handset JAR and applies the game's iPod patches.

Run `make -C games/bounce` for one game or `make -C games/j2me ports` for all seven. Builds need Docker with Linux amd64 support, Cargo, ImageMagick, and the RepriseOS eApp SDK and ARM toolchain. Set `LAB` to the RepriseOS checkout if it is outside the usual sibling directory.

`make -C games/bounce release` writes `games/bounce/build/release/bounce.zip`. The unpacked game is in `games/bounce/build/phoneme/bounce/`.

The shared build bundles the phoneME `lib/` and `appdb/` defaults into `resources.pak` for every port. Ship the pack with its matching `midp.emod`, which contains the file index. The game JAR, streamed audio, soundbank and licenses stay separate. Writable saves live in the game's data folder and take precedence over packed defaults.

For a separate local timing build, run `make -C games/bounce PROFILE=1`. It writes `phoneme-timing.bin` to that game's save folder. Read it with `python3 games/j2me/phoneme/timing.py <trace-file>`. Release builds compile out the profiler.
