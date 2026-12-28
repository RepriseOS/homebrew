"""Catalog entries of PodBox Arcade games, single .pbg files their authors release."""

import hashlib
import json
import re
import struct
import subprocess
import sys
import urllib.request
import zlib
from http.client import HTTPException
from pathlib import Path
from urllib.parse import quote

ROOT = Path(__file__).resolve().parents[1]
LICENCES = ROOT / "catalog/licences"
SCREENSHOTS = ROOT / "catalog/screenshots"
CART_BYTES_MOST = 8 << 20
TEXT_BYTES_MOST = 128 << 10
NOTICE_BYTES_MOST = 8 << 10
# What the engine runs in the first Homebrew extension that opens carts:
# load_header() in its loader.c. Installers offer carts from that version on.
ENGINE_FORMAT = 3
ENGINE_API = 3
FIELDS = {
    "name",
    "kind",
    "description",
    "controls",
    "repo",
    "path",
    "distribution",
    "asset",
    "author",
    "license",
    "license_file",
    "license_sha256",
    "notice",
    "screenshots",
}


class Unavailable(Exception):
    """This one game cannot be listed now; the others can."""


class NeedsNewerEngine(Unavailable):
    pass


def details(slug, config):
    """What a cart's entry in sources.toml says beyond every other entry."""
    if unknown := set(config) - FIELDS:
        raise ValueError(f"{slug} has unknown fields: {', '.join(sorted(unknown))}")
    if not re.fullmatch(r"[\w.-]+\.pbg", config.get("asset", "")):
        raise ValueError(f"{slug} needs the name of its .pbg release file")
    for field in ("author", "license_file"):
        if not isinstance(config.get(field), str) or not config[field].strip():
            raise ValueError(f"{slug} needs {field}")
    licences = config.get("license")
    if not isinstance(licences, list) or not licences:
        raise ValueError(f"{slug} needs a list of SPDX licence ids")
    if not all(re.fullmatch(r"[A-Za-z0-9.-]+", str(name)) for name in licences):
        raise ValueError(f"{slug} has an invalid licence id")
    for name in licences:
        if name.startswith("CC-") and not (LICENCES / f"{name}.txt").is_file():
            raise ValueError(f"{slug} needs catalog/licences/{name}.txt")
    if not re.fullmatch(r"[0-9a-f]{64}", config.get("license_sha256", "")):
        raise ValueError(f"{slug} needs the SHA-256 of the licence file you read")
    notice = config.get("notice", "").strip()
    if len(licences) > 1 and not notice:
        raise ValueError(f"{slug} needs a notice that says what each licence covers")
    if len(notice.encode()) > NOTICE_BYTES_MOST:
        raise ValueError(f"The notice of {slug} is too long")
    screenshots = config.get("screenshots", [])
    if not screenshots and not (SCREENSHOTS / f"{slug}.png").is_file():
        raise ValueError(f"{slug} needs screenshots or catalog/screenshots/{slug}.png")
    return dict(
        asset=config["asset"],
        author=config["author"],
        license=licences,
        license_file=config["license_file"],
        license_sha256=config["license_sha256"],
        notice=notice,
        screenshots=screenshots,
    )


def read_cart(data):
    """The id and version of a whole and undamaged cart."""
    at, first, version = 0, None, ""
    while at < len(data):
        if len(data) - at < 12:
            raise Unavailable("the file ends inside a chunk")
        tag, size = struct.unpack_from("<4sI", data, at)
        payload = data[at + 8 : at + 8 + size]
        if len(data) - at - 12 < size:
            raise Unavailable("the file ends inside a chunk")
        if struct.unpack_from("<I", data, at + 8 + size)[0] != zlib.crc32(payload):
            raise Unavailable("a chunk is damaged")
        if first is None:
            if tag != b"PBG1" or size < 20:
                raise Unavailable("the file is not an Arcade game")
            first = payload[12:20].hex()
            made_for = struct.unpack_from("<HH", payload)
            if made_for[0] > ENGINE_FORMAT or made_for[1] > ENGINE_API:
                raise NeedsNewerEngine("it needs a newer Arcade engine")
        elif tag == b"META":
            field = 0
            while size - field >= 3:
                kind, length = struct.unpack_from("<BH", payload, field)
                if kind == 3:
                    text = payload[field + 3 : field + 3 + length]
                    version = text.decode("utf-8", "replace").strip()
                field += 3 + length
        at += 12 + size
    if first is None:
        raise Unavailable("the file is empty")
    return first, version


def download(asset):
    if asset["size"] > CART_BYTES_MOST:
        raise Unavailable("the file is too large")
    try:
        with urllib.request.urlopen(asset["browser_download_url"], timeout=60) as reply:
            data = reply.read(CART_BYTES_MOST + 1)
    except (OSError, HTTPException) as problem:
        raise Unavailable(f"the download failed: {problem}") from problem
    digest = hashlib.sha256(data).hexdigest()
    if len(data) != asset["size"] or asset.get("digest") != f"sha256:{digest}":
        raise Unavailable("the download differs from what GitHub lists")
    return data, digest


def is_gone(error):
    """Whether gh failed for this repository alone. Anything else stops the run,
    so an outage of GitHub leaves the published catalog as it is."""
    return any(sign in error for sign in (b"HTTP 404", b"HTTP 451", b"access blocked"))


def licence_text(source, tag):
    """The author's licence file at that release, then the texts it links to."""
    path = f"repos/{source['repo']}/contents/{quote(source['license_file'])}"
    run = subprocess.run(
        ["gh", "api", f"{path}?ref={quote(tag, safe='')}"]
        + ["-H", "Accept: application/vnd.github.raw"],
        capture_output=True,
    )
    if run.returncode:
        if is_gone(run.stderr):
            raise Unavailable(f"{source['license_file']} is missing at {tag}")
        raise RuntimeError(run.stderr.decode(errors="replace"))
    if hashlib.sha256(run.stdout).hexdigest() != source["license_sha256"]:
        raise Unavailable(
            f"{source['license_file']} changed at {tag}. Read it, then update "
            "license, notice and license_sha256"
        )
    texts = [run.stdout.decode().strip()]
    for name in source["license"]:
        file = LICENCES / f"{name}.txt"
        if file.is_file():
            texts.append(file.read_text().strip())
    text = "\n\n\n".join(texts) + "\n"
    if len(text.encode()) > TEXT_BYTES_MOST:
        raise Unavailable("the licence texts are too long")
    return text


def listing(source, releases):
    """The entry with its newest stable release, or without one offline."""
    hidden = ("asset", "license_file", "license_sha256")
    entry = {key: value for key, value in source.items() if key not in hidden}
    entry.update(cart_id=None, version=None, release=None, package=None)
    ref = "HEAD"
    if releases is not None:
        found = [
            (release["published_at"], release, asset)
            for release in releases
            for asset in release["assets"]
            if asset["name"] == source["asset"]
        ]
        if not found:
            raise Unavailable(f"no stable release has {source['asset']}")
        # The newest one the engine runs.
        found.sort(key=lambda item: item[0], reverse=True)
        for _, release, asset in found:
            data, digest = download(asset)
            try:
                cart_id, version = read_cart(data)
                break
            except NeedsNewerEngine:
                continue
        else:
            raise Unavailable("every release needs a newer Arcade engine")
        ref = release["tag_name"]
        text = licence_text(source, ref)
        entry.update(
            cart_id=cart_id,
            version=version or ref.removeprefix("v"),
            release=release["html_url"],
            package=dict(
                url=asset["browser_download_url"], size=asset["size"], sha256=digest
            ),
            license_text=text,
        )
    repo, ref = source["repo"], quote(ref, safe="")
    entry["source_url"] = (
        f"https://github.com/{repo}/tree/{ref}/{quote(source['path'])}".rstrip("/")
    )
    raw = f"https://raw.githubusercontent.com/{repo}/{ref}"
    entry["screenshots"] = [
        f"{raw}/{quote(path)}" for path in source["screenshots"]
    ] or [
        "https://raw.githubusercontent.com/RepriseOS/homebrew/main/catalog/"
        f"screenshots/{source['id']}.png"
    ]
    return entry


def listings(entries, releases):
    """Every cart that can be listed. A problem with one leaves out that one."""
    result, ids = [], {}
    for source in entries:
        try:
            entry = listing(source, releases.get(source["repo"]))
        except Unavailable as problem:
            print(f"::warning::{source['id']} is left out: {problem}", file=sys.stderr)
            continue
        cart_id = entry["cart_id"]
        if cart_id and ids.setdefault(cart_id, source["id"]) != source["id"]:
            print(
                f"::warning::{source['id']} is left out: "
                f"it has the cart id of {ids[cart_id]}",
                file=sys.stderr,
            )
            continue
        result.append(entry)
    return result


def releases_of(repo):
    """The stable releases, none for a repository that is gone or blocked."""
    run = subprocess.run(
        ["gh", "api", "--paginate", "--slurp", f"repos/{repo}/releases?per_page=100"],
        capture_output=True,
    )
    if run.returncode:
        if is_gone(run.stderr):
            return []
        raise RuntimeError(run.stderr.decode(errors="replace"))
    return [
        release
        for page in json.loads(run.stdout)
        for release in page
        if not release["draft"] and not release["prerelease"]
    ]
