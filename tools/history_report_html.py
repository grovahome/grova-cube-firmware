"""Embed a private history report in the local offline viewer."""

import json
from pathlib import Path

from local_files import write_private_text


def write_html(report, destination):
    if destination.suffix.lower() not in (".html", ".htm"):
        raise ValueError("Choose a new .html file")
    template = Path(__file__).with_name("history_report.html").read_text(encoding="utf-8")
    # Keep even a literal closing script tag inside the inert JSON data block.
    payload = json.dumps(report, allow_nan=False, separators=(",", ":")).replace("<", r"\u003c")
    write_private_text(destination, template.replace("__REPORT_DATA__", payload))
