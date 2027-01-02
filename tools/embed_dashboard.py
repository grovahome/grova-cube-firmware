"""Assemble the Founder dashboard as a single, streamable gzip member."""

import argparse
import gzip
import json
from pathlib import Path
import re
import zlib

DASHBOARD = Path(__file__).resolve().parents[1] / "src/controller/dashboard"


def dashboard_fragment(path):
    """Drop standalone JS comments, retaining line numbers and ASI boundaries."""
    source = path.read_text(encoding="utf-8")
    # Leave fragments with possible multiline literals or block notices intact.
    # Keep in sync with tests/controller/dashboard_source.cjs.
    if path.suffix == ".js" and not any(marker in source for marker in ("`", "/*", "\\\n")):
        return re.sub(r"(?m)^[ \t]*// [^\n]*", "", source)
    return source


def read_dashboard(directory=DASHBOARD):
    """Join dashboard fragments, normalizing checkout line endings to LF."""
    names = json.loads((directory / "index.json").read_text(encoding="utf-8"))
    if not isinstance(names, list) or not names or not all(
        isinstance(name, str) and re.fullmatch(r"[a-z][a-z0-9-]*\.(?:html|css|js)", name) for name in names
    ):
        raise ValueError("Expected an ordered list of dashboard filenames")
    available = {path.name for path in directory.iterdir() if path.suffix in {".html", ".css", ".js"}}
    if len(names) != len(set(names)) or set(names) != available:
        raise ValueError("Dashboard index must list every HTML, CSS and JS file exactly once")
    page = "".join(dashboard_fragment(directory / name) for name in names)
    if ')HTML"' in page or "\0" in page:
        raise ValueError("Dashboard contains a C++ raw string delimiter or NUL byte")
    return page


def write_if_changed(path, content):
    data = content.encode("utf-8")
    if not path.exists() or path.read_bytes() != data:
        path.write_bytes(data)


# Limit back references to the size of one transfer turn. The ROM decoder
# can then use its output chunk as its entire rolling dictionary.
WINDOW_BITS = 14


def pack_dashboard(page):
    encoder = zlib.compressobj(level=9, wbits=16 + WINDOW_BITS)
    packed = encoder.compress(page) + encoder.flush()
    # The device passes the raw deflate stream between these fixed fields to tinfl.
    if packed[:4] != b'\x1f\x8b\x08\x00' or gzip.decompress(packed) != page:
        raise ValueError("Invalid dashboard gzip member or variable-length header")
    return packed


def generate(destination):
    page = read_dashboard().encode("utf-8")
    packed = pack_dashboard(page)
    lines = ['"' + ''.join(f'\\x{byte:02x}' for byte in packed[i:i+32]) + '"'
             for i in range(0, len(packed), 32)]
    destination.mkdir(parents=True, exist_ok=True)
    write_if_changed(destination / "grova_dashboard.inc",
                     f"constexpr size_t DashboardBytes = {len(page)};\n"
                     f"constexpr size_t DashboardWindow = {1 << WINDOW_BITS};\n"
                     "const char DashboardGzip[] PROGMEM =\n" + "\n".join(lines) + ";\n")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("destination", type=Path)
    generate(parser.parse_args().destination)
