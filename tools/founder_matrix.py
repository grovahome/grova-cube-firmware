"""Read the Founder feature matrix, ignoring historical progress summaries."""

from pathlib import Path
import re


ROADMAP = Path(__file__).resolve().parents[1] / "docs" / "MASTER_ROADMAP.md"
TOTAL = 117
MILESTONES = {"Not started", "Partially implemented", "Implemented", "Software tested",
              "Hardware validation pending", "Hardware validated", "Blocked"}


def parse_matrix(text):
    rows = {}
    seen = reading = False
    for raw in text.splitlines():
        line = raw.strip()
        if line == "## Feature matrix":
            if seen:
                raise ValueError("Duplicate Founder feature matrix")
            seen = reading = True
        elif line.startswith("## "):
            reading = False
        elif reading and line.startswith("|"):
            if not line.endswith("|"):
                raise ValueError("Incomplete Founder matrix row")
            cells = tuple(field.strip() for field in line[1:-1].split("|"))
            if cells[0] in ("ID", "---"):
                continue
            if (len(cells) != 9 or not all(cells) or not re.fullmatch(r"[A-Z0-9]+-[0-9]{3}", cells[0])
                    or cells[0] in rows or not re.fullmatch(r"P[0-3]", cells[1])):
                raise ValueError("Expected nine columns and a unique Founder item with a priority")
            milestone, *flags = cells[2].split(" · ")
            if milestone not in MILESTONES or any(flag not in {"G", "N", "S", "H", "A"} for flag in flags):
                raise ValueError(f"Unknown milestone or flag for {cells[0]}")
            rows[cells[0]] = cells
    if len(rows) != TOTAL:
        raise ValueError(f"Expected {TOTAL} Founder items, found {len(rows)}")
    return rows


def is_developed(row):
    return row[2].split(" · ")[0] in ("Software tested", "Hardware validated")
