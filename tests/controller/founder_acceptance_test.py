"""Keep the open acceptance checklist consistent with the live Founder matrix."""

from collections import Counter, defaultdict
from pathlib import Path
import re
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "tools"))
from founder_matrix import ROADMAP, is_developed, parse_matrix


LEDGER = ROADMAP.with_name("founder-acceptance.md")


def is_final(row):
    """The matrix closes a software result only where no bench gate remains."""
    milestone, *flags = row[2].split(" · ")
    return milestone == "Hardware validated" or (milestone == "Software tested" and "H" not in flags)


def tables(text):
    """Read the summary and the per-fixture checklists without using line numbers."""
    heading = None
    for line in text.splitlines():
        if line.startswith("## "):
            heading = line[3:].strip()
        elif line.startswith("|"):
            fields = [cell.strip() for cell in line.strip("|").split("|")]
            if fields[0] not in ("---", "ID", "Prüfaufbau"):
                yield heading, fields


class FounderAcceptanceTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.ledger = LEDGER.read_text(encoding="utf-8")
        cls.matrix = parse_matrix(ROADMAP.read_text(encoding="utf-8"))
        cls.pending = {key: row for key, row in cls.matrix.items() if not is_final(row)}
        cls.tasks = []
        cls.summary = []
        for heading, cells in tables(cls.ledger):
            if cells[0] == "Gesamt" or cells[0].startswith("["):
                cls.summary.append(cells)
            else:
                cls.tasks.append((heading, cells))

    def test_exactly_one_row_per_open_item(self):
        actual = Counter(fields[0] for _, fields in self.tasks)
        self.assertEqual(actual, Counter(self.pending.keys()))

    def test_priorities_dependencies_and_evidence(self):
        for heading, fields in self.tasks:
            with self.subTest(section=heading, item=fields[0]):
                self.assertEqual(len(fields), 5)
                item, priority, dependencies, action, evidence = fields
                source = self.pending[item]
                self.assertEqual(priority, source[1])
                self.assertEqual(dependencies, source[4])
                self.assertTrue(action and evidence)

    def test_summary_by_fixture_and_priority(self):
        groups = defaultdict(Counter)
        for heading, fields in self.tasks:
            groups[heading][fields[1]] += 1
        groups["Gesamt"] = Counter(row[1] for row in self.pending.values())
        expected = {}
        for title, counts in groups.items():
            expected[title] = [counts[f"P{i}"] for i in range(4)] + [sum(counts.values())]
        actual = {}
        for label, *values in self.summary:
            title = re.sub(r"^\[(.+)\]\(#[^)]+\)$", r"\1", label)
            self.assertNotIn(title, actual)
            actual[title] = list(map(int, values))
        self.assertEqual(actual, expected)

    def test_progress_uses_matrix_not_historical_snapshots(self):
        total = len(self.matrix)
        developed = sum(map(is_developed, self.matrix.values()))
        remaining = len(self.pending)
        self.assertIn(f"{remaining} offen · {developed} von {total} entwickelt · "
                      f"{total - remaining} von {total} abschließend validiert", self.ledger)

    def test_local_evidence_links(self):
        for relative, fragment in re.findall(r"\]\(([^)#]*)(?:#([^)]*))?\)", self.ledger):
            with self.subTest(document=relative, anchor=fragment):
                path = LEDGER.parent / relative if relative else LEDGER
                self.assertTrue(path.is_file())
                if fragment:
                    headings = re.findall(r"^#+ +(.+)", path.read_text(encoding="utf-8"), re.MULTILINE)
                    anchors = {re.sub(r"[^\w -]", "", title.lower()).replace(" ", "-") for title in headings}
                    self.assertIn(fragment, anchors)


if __name__ == "__main__":
    unittest.main()
