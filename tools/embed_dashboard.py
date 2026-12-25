"""Assemble the Founder dashboard and emit both HTTP representations for flash."""

import argparse
import gzip
from io import BytesIO
import json
from pathlib import Path
import re

DASHBOARD = Path(__file__).resolve().parents[1] / "src/controller/dashboard"


def read_dashboard(directory=DASHBOARD):
    """Join fragments verbatim, normalizing checkout line endings to LF."""
    names = json.loads((directory / "index.json").read_text(encoding="utf-8"))
    if not isinstance(names, list) or not names or not all(
        isinstance(name, str) and re.fullmatch(r"[a-z][a-z0-9-]*\.(?:html|css|js)", name) for name in names
    ):
        raise ValueError("Expected an ordered list of dashboard filenames")
    available = {path.name for path in directory.iterdir() if path.suffix in {".html", ".css", ".js"}}
    if len(names) != len(set(names)) or set(names) != available:
        raise ValueError("Dashboard index must list every HTML, CSS and JS file exactly once")
    page = "".join((directory / name).read_text(encoding="utf-8") for name in names)
    if ')HTML"' in page or "\0" in page:
        raise ValueError("Dashboard contains a C++ raw string delimiter or NUL byte")
    return page


def write_if_changed(path, content):
    data = content.encode("utf-8")
    if not path.exists() or path.read_bytes() != data:
        path.write_bytes(data)


def generate(destination):
    page = read_dashboard()
    buffer = BytesIO()
    with gzip.GzipFile(fileobj=buffer, mode="wb", filename="", mtime=0, compresslevel=9) as archive:
        archive.write(page.encode("utf-8"))
    packed = buffer.getvalue()
    lines = ['"' + ''.join(f'\\x{byte:02x}' for byte in packed[i:i+32]) + '"'
             for i in range(0, len(packed), 32)]
    destination.mkdir(parents=True, exist_ok=True)
    write_if_changed(destination / "grova_dashboard.inc", f'R"HTML({page})HTML"\n')
    write_if_changed(destination / "grova_dashboard_gzip.inc", "\n".join(lines) + "\n")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("destination", type=Path)
    generate(parser.parse_args().destination)
