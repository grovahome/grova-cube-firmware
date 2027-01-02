"""Generate two offline report fixtures using invented readings and private test journals."""

from contextlib import closing
from pathlib import Path
import sqlite3
import sys
import tempfile

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "tools"))
from archive_history import configure
from cycle_journal import initialize, change_phase, observe, finish
from history_report import DAY, cycle_report, period_report
from history_report_html import write_html


def examples(destination):
    start = 1_704_067_200
    now = start + 24 * DAY
    board = "grova-core-112233aabbcc"
    sensor = "SHT4x · Beispieldaten"
    keys = [(sensor, "climate.temperature_c"), (sensor, "climate.humidity_pct")]
    with tempfile.TemporaryDirectory() as temp:
        archive = Path(temp) / "archive.sqlite"
        configure(archive, board, 30, now)
        with closing(sqlite3.connect(archive)) as db, db:
            for day in range(24):
                if day == 16:
                    continue
                for index, (_, signal) in enumerate(keys):
                    for hour in (4, 12, 20):
                        value = (18 + day % 5 + hour / 4) if not index else (73 - day % 7 - hour)
                        if day == 19 and hour == 4:
                            value = None
                        db.execute("INSERT INTO points VALUES(?,?,?,?, 'sensor', ?, ?, ?, ?, ?)",
                                   (start + day * DAY + hour * 3600, sensor, signal, "%" if index else "C",
                                    hour * 3600000, value, 0 if value is not None else None, board, "ab" * 8))
        journals = []
        for n in range(2):
            first = start + n * 12 * DAY
            path = Path(temp) / f"cycle-{n}.sqlite"
            initialize(path, "private", first, board, [("Anzucht", 0), ("Wachstum", 0), ("Abschluss", 0)])
            for i in range(1, 3):
                change_phase(path, "next", first + i * 4 * DAY, i - 1)
            for i in range(6 + n):
                observe(path, first + i * DAY, "watering", "Private observation")
            finish(path, first + 12 * DAY - 1)
            journals.append(path)
        daily = period_report(archive, board, keys, now, start=start, until=now)
        cycles = cycle_report(archive, journals, now, temperature_source=sensor, humidity_source=sensor)
        write_html(daily, destination / "daily.html")
        write_html(cycles, destination / "cycles.html")


if __name__ == "__main__":
    examples(Path(sys.argv[1]))
