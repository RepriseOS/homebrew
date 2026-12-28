"""Generate the homebrew catalog from reviewed sources and stable GitHub Releases."""

import argparse
import json
import re
import subprocess
import tomllib
from urllib.parse import quote
from pathlib import Path

import carts

ROOT = Path(__file__).resolve().parents[1]
FIRST_PARTY = "RepriseOS/homebrew"
VERSION = re.compile(r"[0-9]+(?:\.[0-9]+){1,2}")


def game_details(slug, config):
    description = config.get("description")
    if not isinstance(description, str) or not description.strip():
        raise ValueError(f"{slug} needs a game description")

    controls = config.get("controls")
    if not isinstance(controls, list) or not controls:
        raise ValueError(f"{slug} needs a list of controls")
    for index, control in enumerate(controls, start=1):
        if not isinstance(control, dict) or set(control) != {"input", "action"}:
            raise ValueError(f"{slug} control {index} needs an input and an action")
        if not all(
            isinstance(value, str) and value.strip() for value in control.values()
        ):
            raise ValueError(f"{slug} control {index} needs nonempty text")
    return {"description": description, "controls": controls}


def sources():
    registry = tomllib.loads((ROOT / "catalog/sources.toml").read_text())
    entries = []
    ids = set()
    for slug, config in registry.items():
        repo = config.get("repo", FIRST_PARTY)
        kind = config.get("kind", "game")
        package_id = config.get("id", slug)
        distribution = config.get("distribution", "source")
        if not re.fullmatch(r"[a-z0-9]+(?:-[a-z0-9]+)*", slug):
            raise ValueError(f"Invalid catalog key: {slug}")
        if not re.fullmatch(r"[a-z0-9][a-z0-9-]*", package_id) or package_id in ids:
            raise ValueError(f"Invalid or duplicate package ID: {package_id}")
        ids.add(package_id)
        if kind not in {"game", "app"} or distribution not in {
            "package",
            "source",
            "cart",
        }:
            raise ValueError(f"Invalid kind or distribution for {slug}")
        if not re.fullmatch(r"[\w.-]+/[\w.-]+", repo):
            raise ValueError(f"Invalid GitHub repository: {repo}")
        path = config.get("path", f"{kind}s/{slug}" if repo == FIRST_PARTY else "")
        if path and any(part in {"", ".", ".."} for part in path.split("/")):
            raise ValueError(f"Invalid source path: {path}")
        if distribution == "cart":
            entries.append(
                dict(
                    id=package_id,
                    name=config["name"],
                    kind=kind,
                    repo=repo,
                    path=path,
                    distribution=distribution,
                    **carts.details(slug, config),
                    **game_details(slug, config),
                )
            )
            continue
        if repo == FIRST_PARTY:
            for file in ("README.md", "Makefile", "screenshots/gameplay.png"):
                if not (ROOT / path / file).is_file():
                    raise ValueError(f"Missing {path}/{file}")
        entries.append(
            dict(
                id=package_id,
                name=config["name"],
                kind=kind,
                repo=repo,
                path=path,
                distribution=distribution,
                tag_prefix=config.get(
                    "tag_prefix", f"{slug}/v" if repo == FIRST_PARTY else "v"
                ),
                **(game_details(slug, config) if kind == "game" else {}),
            )
        )
    return entries


def github_releases(repo):
    raw = subprocess.check_output(
        ["gh", "api", "--paginate", "--slurp", f"repos/{repo}/releases?per_page=100"]
    )
    return [
        release
        for page in json.loads(raw)
        for release in page
        if not release["draft"] and not release["prerelease"]
    ]


def listing(source, releases, suffix=".zip"):
    candidates = []
    for release in releases:
        tag = release["tag_name"]
        if not tag.startswith(source["tag_prefix"]):
            continue
        version = tag[len(source["tag_prefix"]) :]
        names = {asset["name"] for asset in release["assets"]}
        if source["distribution"] == "package" and source["id"] + suffix not in names:
            if suffix == ".eapp" or source["id"] + ".eapp" in names:
                continue
        if VERSION.fullmatch(version):
            candidates.append((tuple(map(int, version.split("."))), version, release))
    entry = dict(source, version=None, release=None, package=None)
    ref = "HEAD"
    if candidates:
        _, version, release = max(candidates, key=lambda item: item[0])
        ref = release["tag_name"]
        entry.update(version=version, release=release["html_url"])
        if source["distribution"] == "package":
            filename = source["id"] + suffix
            asset = next((a for a in release["assets"] if a["name"] == filename), None)
            if not asset or not re.fullmatch(
                r"sha256:[0-9a-f]{64}", asset.get("digest") or ""
            ):
                raise ValueError(
                    f"{release['tag_name']} needs {filename} with a SHA-256 digest"
                )
            entry["package"] = dict(
                url=asset["browser_download_url"],
                size=asset["size"],
                sha256=asset["digest"].removeprefix("sha256:"),
            )
    path = quote(source["path"])
    repo = source["repo"]
    ref = quote(ref, safe="")
    entry["source_url"] = f"https://github.com/{repo}/tree/{ref}/{path}".rstrip("/")
    if repo == FIRST_PARTY:
        entry["screenshots"] = [
            f"https://raw.githubusercontent.com/{repo}/{ref}/{path}/screenshots/gameplay.png"
        ]
    return entry


def packages(source, releases):
    # Older installers read only the top-level ZIP. Each format has its own latest version.
    entry = listing(source, releases)
    if source["distribution"] == "package":
        file = listing(source, releases, ".eapp")
        if file["package"]:
            entry["eapp"] = {
                key: file[key]
                for key in (
                    "version",
                    "release",
                    "package",
                    "source_url",
                    "screenshots",
                )
                if key in file
            }
    return entry


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "--released", action="store_true", help="look up stable GitHub releases"
    )
    parser.add_argument("--out", type=Path, default=ROOT / "build/catalog-v1.json")
    args = parser.parse_args()
    entries = sources()
    games = [entry for entry in entries if entry["distribution"] == "cart"]
    entries = [entry for entry in entries if entry["distribution"] != "cart"]
    repos = {entry["repo"] for entry in entries}
    releases = {repo: github_releases(repo) if args.released else [] for repo in repos}
    result = [packages(entry, releases[entry["repo"]]) for entry in entries]
    cart_repos = {entry["repo"] for entry in games} if args.released else ()
    cart_releases = {repo: carts.releases_of(repo) for repo in cart_repos}
    # Keep carts separate so older installers never treat them as ZIP files.
    document = {
        "schema": 1,
        "entries": result,
        "carts": carts.listings(games, cart_releases),
    }
    args.out.parent.mkdir(parents=True, exist_ok=True)
    args.out.write_text(json.dumps(document, indent=2) + "\n")


if __name__ == "__main__":
    main()
