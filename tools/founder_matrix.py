"""Read the Founder feature matrix, ignoring historical progress summaries."""

from pathlib import Path
import re


ROADMAP = Path(__file__).resolve().parents[1] / "docs" / "MASTER_ROADMAP.md"
LEDGER = ROADMAP.with_name("founder-acceptance.md")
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


def is_final(row):
    """The matrix closes a software result only where no bench gate remains."""
    milestone, *flags = row[2].split(" · ")
    return milestone == "Hardware validated" or (milestone == "Software tested" and "H" not in flags)


def acceptance_tables(text):
    """Read the summary and the per-fixture checklists without using line numbers."""
    heading = None
    for line in text.splitlines():
        if line.startswith("## "):
            heading = line[3:].strip()
        elif line.startswith("|"):
            fields = [cell.strip() for cell in line.strip("|").split("|")]
            if fields[0] not in ("---", "ID", "Prüfaufbau"):
                yield heading, fields


def open_items(matrix, ledger):
    """Require a single matching checklist entry for every unresolved feature."""
    pending = {key: row for key, row in matrix.items() if not is_final(row)}
    items = {}
    for heading, cells in acceptance_tables(ledger):
        if cells[0] == "Gesamt" or cells[0].startswith("["):
            continue
        if not heading or len(cells) != 5 or not all(cells):
            raise ValueError("Incomplete acceptance checklist row")
        key, priority, dependencies, action, evidence = cells
        if (key in items or key not in pending or priority != pending[key][1]
                or dependencies != pending[key][4]):
            raise ValueError(f"Duplicate or conflicting acceptance row for {key}")
        items[key] = dict(priority=priority, fixture=heading, dependencies=dependencies,
                          next_step=action, evidence=evidence)
    if items.keys() != pending.keys():
        raise ValueError("Open features missing from the acceptance checklist")
    return items
