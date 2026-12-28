# RepriseOS homebrew

Games and apps for the RepriseOS Homebrew extension.

| [![Doom gameplay](games/doom/screenshots/gameplay.png)](games/doom/)<br>[Doom](games/doom/) | [![Gravity Defied gameplay](games/gravity-defied/screenshots/gameplay.png)](games/gravity-defied/)<br>[Gravity Defied](games/gravity-defied/) | [![Bounce gameplay](games/bounce/screenshots/gameplay.png)](games/bounce/)<br>[Bounce](games/bounce/) | [![Diamond Rush gameplay](games/diamond-rush/screenshots/gameplay.png)](games/diamond-rush/)<br>[Diamond Rush (WIP)](games/diamond-rush/) |
|:---:|:---:|:---:|:---:|
| [![Sonic Unleashed gameplay](games/sonic-unleashed/screenshots/gameplay.png)](games/sonic-unleashed/)<br>[Sonic Unleashed (WIP)](games/sonic-unleashed/) | [![Block Breaker Deluxe 2 gameplay](games/block-breaker-deluxe-2/screenshots/gameplay.png)](games/block-breaker-deluxe-2/)<br>[Block Breaker Deluxe 2 (WIP)](games/block-breaker-deluxe-2/) | [![Worms 2007 gameplay](games/worms-2007/screenshots/gameplay.png)](games/worms-2007/)<br>[Worms 2007 (WIP)](games/worms-2007/) | [![Plants vs. Zombies gameplay](games/plants-vs-zombies/screenshots/gameplay.png)](games/plants-vs-zombies/)<br>[Plants vs. Zombies (WIP)](games/plants-vs-zombies/) |
| [![2048 gameplay](games/2048/screenshots/gameplay.png)](games/2048/)<br>[2048](games/2048/) | [![Spacerocks gameplay](games/spacerocks/screenshots/gameplay.png)](games/spacerocks/)<br>[Spacerocks](games/spacerocks/) | [![Invadrox gameplay](games/invadrox/screenshots/gameplay.png)](games/invadrox/)<br>[Invadrox](games/invadrox/) | [![Dice gameplay](apps/dice/screenshots/gameplay.png)](apps/dice/)<br>[Dice](apps/dice/) |

## Install

Enable the Homebrew extension. Extract a release ZIP at the root of the iPod. If the release has an `.eapp` file, or you built one, copy it into `/Reprise/Games/` for a game or `/Reprise/Apps/` for an app. An `.eapp` file needs Homebrew 0.4.0. Eject the iPod and open **Extras → Games** or **Extras → Apps**. Saves live separately under `/Reprise/Data/Games/` and `/Reprise/Data/Apps/`.

PodBox Arcade games are single `.pbg` files. Copy them into `/Reprise/Games/` or `/Reprise/Apps/`. The [catalog](catalog/sources.toml) links to the games their authors release.

## Build

Install the [eApp SDK](https://github.com/RepriseOS/eapp-sdk) next to this
checkout as `eapp-sdk/`. To match CI, run these commands from the Homebrew root.

```sh
git clone https://github.com/RepriseOS/eapp-sdk.git ../eapp-sdk
git -C ../eapp-sdk checkout --detach "$(cat eapp-sdk.lock)"
```

Use Python 3.11 or later, GNU make and Rockbox ARM GCC 9.5.0 on PATH.
For other locations, export `SDK` as the absolute SDK directory and
`CROSS_COMPILE` as the compiler prefix including the trailing hyphen.
Run `make check check-written-credits` to validate package credits.
To update the SDK, submit the full tested Git commit in `eapp-sdk.lock`.

Run `python3.11 tools/release.py <game>/v<version>` to build the same `.eapp` file as the tag workflow. For example, `bounce/v0.1` writes `games/bounce/build/release/bounce.eapp`. Doom packages both Freedoom phases. Each Java ME package includes its handset game data and Java runtime. See the [Java ME build tools](games/j2me/README.md).

The [catalog submission and release guide](catalog/README.md) covers first-party releases and third-party submissions.
