"""Precompress the exact UTF-8 dashboard served by Founder for clients offering gzip."""

import argparse
import gzip
from io import BytesIO
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


def generate(destination):
    # C++ normalizes source line endings to LF before parsing the raw string literal.
    source = (ROOT / "src/controller/page.h").read_text(encoding="utf-8")
    prefix = 'static const char FOUNDER_PAGE[] PROGMEM = R"HTML('
    suffix = ')HTML";'
    if source.count(prefix) != 1 or source.count(suffix) != 1 or not source.rstrip().endswith(suffix):
        raise ValueError("Expected one complete Founder dashboard raw string")
    page = source.split(prefix, 1)[1].rsplit(suffix, 1)[0].encode("utf-8")
    buffer = BytesIO()
    with gzip.GzipFile(fileobj=buffer, mode="wb", filename="", mtime=0, compresslevel=9) as archive:
        archive.write(page)
    packed = buffer.getvalue()
    lines = ['"' + ''.join(f'\\x{byte:02x}' for byte in packed[i:i+32]) + '"'
             for i in range(0, len(packed), 32)]
    header = destination / "grova_dashboard_gzip.inc"
    content = "\n".join(lines) + "\n"
    destination.mkdir(parents=True, exist_ok=True)
    if not header.exists() or header.read_text(encoding="ascii") != content:
        header.write_text(content, encoding="ascii", newline="\n")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("destination", type=Path)
    generate(parser.parse_args().destination)
