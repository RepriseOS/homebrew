# Homebrew catalog

Open a PR adding your game or app to `sources.toml`. Include its source repository, where to find the build instructions, and a release link if a package is available.

```toml
[my-game]
name = "My Game"
description = "Guide a marble through a maze to the exit."
controls = [
    { input = "Wheel", action = "Turn left or right." },
    { input = "Center", action = "Move forward." },
]
repo = "your-name/my-game"
distribution = "package"
```

For games, write a one-sentence description and list the iPod controls in display order. Use `kind = "app"` for apps. Source-only ports can omit `distribution`. Set `path` and `tag_prefix` for a monorepo. The table key defaults to the package ID. Set `id` if the install folder has another name.

External releases use tags such as `v1.0`. First-party tags use the package folder, for example `doom/v1.3` or `dice/v1.0`. Each first-party tag builds its package, checks the package ID and version against the catalog and tag, and attaches `<id>.eapp` and `<id>.zip` to the release. Use `python3.11 tools/release.py <tag>` to run the same build locally. Keep third-party handset JARs and generated packages out of Git.

Run `python3.11 tools/catalog.py` for an offline preview, or add `--released` to resolve stable releases using the GitHub CLI. The scheduled workflow writes `catalog-v1.json` to the `catalog` branch. Each entry keeps the newest `<id>.zip` in `package` and the newest `<id>.eapp` in `eapp.package`. Each format has its own version and SHA-256 digest.

## PodBox Arcade games

The Homebrew extension also opens [PodBox Arcade](https://github.com/anthonyfletcher/podbox) games, which are single `.pbg` files. The catalog links to the file in your own GitHub release.

Write one in the [Arcade IDE](https://anthonyfletcher.github.io/podbox/ide/), which runs in a browser. The [Arcade manual](https://github.com/anthonyfletcher/podbox/blob/master/arcade/manual/README.md) describes the language and every function.

```toml
[my-arcade-game]
name = "My Arcade Game"
description = "Guide a marble through a maze to the exit."
controls = [
    { input = "Wheel", action = "Turn left or right." },
]
repo = "your-name/my-arcade-game"
distribution = "cart"
asset = "mygame.pbg"
author = "Your Name"
license = ["MIT", "CC-BY-SA-3.0"]
license_file = "LICENSE"
license_sha256 = "<SHA-256 of that file>"
notice = """
My Arcade Game
Copyright (c) 2026 Your Name

The music is by Someone Else, under CC BY-SA 3.0.
https://creativecommons.org/licenses/by-sa/3.0/
"""
screenshots = ["docs/screenshot.png"]
```

- `asset` is the name of the release file. The newest stable release that has it is listed. Any tag name works.
- `license` lists the SPDX ID of every licence in the game.
- `license_file` is a path in your repository. The iPod shows its text under **Settings → RepriseOS Info**.
- `notice` is shown there too. Name every outside work in the game with its author, source and licence. With more than one licence, say what each one covers.
- A `CC-` licence needs its full text in `catalog/licences/`.
- `screenshots` are paths in your repository. Without them, add `catalog/screenshots/<key>.png`.

A game is left out of the catalog with a warning in these cases:

- No stable release has the file.
- The file is damaged.
- The file has the cart ID of another game in the catalog. Give every game its own.
- Every release needs a newer Arcade engine than the one in Homebrew. An older release that runs is listed instead.
- The licence file differs from `license_sha256`. Read the new text and update `license`, `notice` and `license_sha256`.

The games are in the `carts` list of `catalog-v1.json`. Each entry has the cart ID, size and SHA-256 of the file.
