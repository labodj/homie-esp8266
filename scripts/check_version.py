"""Check the PlatformIO, Arduino and advertised firmware versions before release."""

import argparse
import json
import re
from pathlib import Path

root = Path(__file__).resolve().parents[1]
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("tag", nargs="?", help="optional release tag, e.g. v4.1.4")
args = parser.parse_args()
version = json.loads((root / "library.json").read_text(encoding="utf-8"))["version"]
if not re.fullmatch(r"[0-9]+\.[0-9]+\.[0-9]+(?:[-+][0-9A-Za-z.-]+)?", version):
    raise SystemExit(f"Invalid library.json version: {version!r}")
if args.tag is not None and args.tag != f"v{version}":
    raise SystemExit(f"Tag {args.tag!r} does not match library.json version {version!r}")

for filename, pattern in (
    ("library.properties", r"^version\s*=\s*(\S+)\s*$"),
    ("src/Homie/Constants.hpp", r'\bHOMIE_ESP8266_VERSION\[\]\s*=\s*"([^"]+)"'),
):
    versions = re.findall(pattern, (root / filename).read_text(encoding="utf-8"), re.MULTILINE)
    if versions != [version]:
        raise SystemExit(f"{filename}: expected version {version!r}, found {versions!r}")
