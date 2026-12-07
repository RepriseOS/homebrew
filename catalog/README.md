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

External releases use tags such as `v1.0`. First-party tags use the package folder, for example `doom/v1.3` or `dice/v1.0`. Each first-party tag builds its package, checks the package ID and version against the catalog and tag, and attaches `<id>.zip` to the release. Use `python3.11 tools/release.py <tag>` to run the same build locally. Keep third-party handset JARs and generated packages out of Git.

Run `python3.11 tools/catalog.py` for an offline preview, or add `--released` to resolve stable releases using the GitHub CLI. The scheduled workflow writes `catalog-v1.json` to the `catalog` branch. Package entries use the release asset named `<id>.zip` and its SHA-256 digest.
