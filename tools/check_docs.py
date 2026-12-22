"""Check the generated documentation offline, including GitHub Pages subpath links."""

import json
import re
import tomllib
from collections.abc import Iterator
from pathlib import Path
from urllib.parse import unquote, urljoin, urlsplit
from xml.etree import ElementTree as ET

from bs4 import BeautifulSoup

SITE = Path("site")
BASE = "https://labodj.github.io/homie-esp8266/"


def navigation(entries: list[dict]) -> Iterator[str]:
    """Flatten the nested Zensical navigation into source paths."""
    for entry in entries:
        for value in entry.values():
            if isinstance(value, list):
                yield from navigation(value)
            else:
                yield value


def check() -> Iterator[str]:
    """Match the published pages against the source tree and both generated indexes."""
    config = tomllib.loads(Path("zensical.toml").read_text())["project"]
    sources = {p.relative_to("docs").as_posix() for p in Path("docs").rglob("*.md")}
    sources.discard("README.md")
    nav = set(navigation(config["nav"]))
    if sources != nav:
        yield f"Navigation and Markdown files differ: {sorted(sources ^ nav)}"

    sitemap = ET.parse(SITE / "sitemap.xml")  # noqa: S314 - local build output
    urls = {e.text for e in sitemap.iterfind(".//{*}loc")}
    search = json.loads((SITE / "search.json").read_text())
    indexed = {urljoin(BASE, item["location"].split("#")[0]) for item in search["items"]}
    pages = {}
    anchors = {}
    for source in sorted(sources):
        path = "" if source == "index.md" else source.removesuffix(".md") + "/"
        url = urljoin(BASE, path)
        page = BeautifulSoup((SITE / path / "index.html").read_bytes(), "html.parser")
        pages[url] = page
        anchors[url] = {node["id"] for node in page.select("[id]")}
        if not page.select_one(f'link[rel="canonical"][href="{url}"]'):
            yield f"{source}: incorrect canonical URL"
        # Fenced examples must survive rendering, including those inside details blocks.
        fences = re.findall(r"^[ \t]*```", (Path("docs") / source).read_text(), re.MULTILINE)
        if len(fences) != 2 * len(page.select("article pre code")):
            yield f"{source}: check the rendered code examples"

    for name, actual in [("sitemap", urls), ("search index", indexed)]:
        if actual != pages.keys():
            yield f"Unexpected or missing URLs in {name}: {sorted(actual ^ pages.keys())}"

    yield from check_links(pages, anchors)


def check_links(pages: dict[str, BeautifulSoup], anchors: dict[str, set[str]]) -> Iterator[str]:
    """Resolve relative URLs against the project path, including in-page anchors."""
    for url, page in pages.items():
        for node in page.select("a[href], link[href], img[src], script[src]"):
            href = node.get("href") or node.get("src", "")
            target = urlsplit(urljoin(url, href))
            if target.netloc != urlsplit(BASE).netloc:
                continue
            dest = target._replace(query="", fragment="").geturl()
            if dest in pages:
                if target.fragment and unquote(target.fragment) not in anchors[dest]:
                    yield f"{url}: missing anchor in {href}"
            elif not dest.startswith(BASE) or not (SITE / unquote(dest[len(BASE) :])).is_file():
                yield f"{url}: missing local target {href}"


if __name__ == "__main__":
    errors = sorted(set(check()))
    if errors:
        raise SystemExit("\n".join(errors))
