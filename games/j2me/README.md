# Java ME games

The Java ME ports use [phoneME](https://github.com/slrmoon/j2me-funkey-rgnano). Each build verifies the original handset JAR and applies any game-specific iPod patches.

The [MIT license](LICENSE-MIT) covers our original iPod platform C code, Java helpers and game patches. The phoneME runtime and original handset games retain their respective terms.

Run `make -C games/bounce` for one game or `make -C games/j2me ports` for all ports. Builds need Docker with Linux amd64 support, Cargo, ImageMagick, and the RepriseOS eApp SDK and ARM toolchain. Set `LAB` to the RepriseOS checkout if it is outside the usual sibling directory.

`make -C games/bounce release` writes `games/bounce/build/release/bounce.zip`. The unpacked game is in `games/bounce/build/phoneme/bounce/`.

The shared build bundles the phoneME `lib/` and `appdb/` defaults into `resources.pak` for every port. Some ports also include `graphics.pak` for predecoded PNGs. Ship the packs with their matching `midp.emod`, which contains the file indexes. The game JAR, streamed audio, soundbank and licenses stay separate. Writable saves live in the game's data folder and take precedence over packed defaults.

For a separate local timing build, run `make -C games/bounce PROFILE=1`. It writes `phoneme-timing.bin` to that game's save folder. Read it with `python3 games/j2me/phoneme/timing.py <trace-file>`. Release builds compile out the profiler.

## Handset controls

Tower Bloxx, Pyramid Bloxx, Crazy Penguin Catapult, Gangstar: Crime City and God of War: Betrayal use Menu/Play for up/down, Previous/Next for left/right, and Center for the action button. Turn the wheel to scroll. Menu + Center sends the left soft key. Toggle Hold and unlock for either soft key or the numeric keypad.

Tower Bloxx uses its original Nokia 6101 JAR with a 208×160 landscape canvas, scaled 1.5× to 312×240 with a 4-pixel border on each side.
