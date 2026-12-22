# Docs

Docs are available:

- Locally at [index.md](index.md)
- Online for this fork at [labodj.github.io/homie-esp8266][fork-docs]
- Online upstream at [homieiot.github.io/homie-esp8266][upstream-docs]

For this maintained fork, the local documentation in this repository is the
source of truth when fork-specific behavior differs from upstream.

[fork-docs]: https://labodj.github.io/homie-esp8266/
[upstream-docs]: https://homieiot.github.io/homie-esp8266

## Build and preview

From the repository root, use Python 3.12 and Node.js 24 to match CI.

```sh
python3 -m venv .venv
. .venv/bin/activate
python -m pip install -r docs/requirements.txt
make docs-check
python -m zensical serve
```

Edit the navigation and theme in [zensical.toml](../zensical.toml).
Keep published paths and heading anchors stable so existing links continue to work.
`make docs-build` builds the static site and checks its pages, search index,
code samples, assets and internal links. `make docs-check` also lints Markdown.
A successful CI run on `develop` publishes `site/` to GitHub Pages.
