"""Embed a private history report in the local offline viewer."""

import json
import os
from pathlib import Path


def write_html(report, destination):
    if destination.suffix.lower() not in (".html", ".htm"):
        raise ValueError("Choose a new .html file")
    template = Path(__file__).with_name("history_report.html").read_text(encoding="utf-8")
    # Keep even a literal closing script tag inside the inert JSON data block.
    payload = json.dumps(report, allow_nan=False, separators=(",", ":")).replace("<", r"\u003c")
    page = template.replace("__REPORT_DATA__", payload)
    fd = os.open(destination, os.O_CREAT | os.O_EXCL | os.O_WRONLY, 0o600)
    try:
        with os.fdopen(fd, "w", encoding="utf-8", newline="\n") as output:
            output.write(page)
    except OSError:
        destination.unlink(missing_ok=True)
        raise
