"""Replay a simulated controller checkpoint through the local history tools."""

import csv
import io
import json
import subprocess

from archive_history import backup_archive, configure, export_window, ingest
from history_inventory import inspect_archive


def check_history_checkpoint(root, binary, directory):
    checkpoint = directory / "history.dat"
    snapshot = directory / "history.json"
    archive = directory / "history.sqlite"
    backup = directory / "history-backup.sqlite"
    subprocess.run([binary, "--history-checkpoint", checkpoint], cwd=root, check=True)
    with snapshot.open("wb") as stream:
        subprocess.run([binary, "--history-checkpoint-load", checkpoint], cwd=root, stdout=stream, check=True)

    raw = json.loads(snapshot.read_bytes())
    cube = raw["capture"]["cube_id"]
    boot = raw["capture"]["boot_session_id"]
    selection = [("SHT4x@ch1/0x44", "climate.temperature_c")]
    now = 1800004000  # Synthetic controller clock, independent of the test host.
    configure(archive, cube, 1, now, max_kib=256)
    for counter in ("inserted", "existing"):
        result = ingest(archive, snapshot, cube, selection, now, cube_id=cube, boot=boot)
        assert result[counter] == 120
    inventory = inspect_archive(archive, now)
    series, = inventory["series"]
    assert inventory["retained_points"] == series["identified_points"] == 120
    assert series["measured_points"] == series["timed_points"] == 119 and series["missing_points"] == 1
    saved = backup_archive(archive, backup, now)
    assert saved["points"] == 120
    restored = inspect_archive(backup, now, gap_seconds=60)
    assert restored["series"] == inventory["series"]
    # One missing reading at index 64 separates its two neighbours by 60 s.
    interruption, = restored["interruptions"]
    assert interruption["count"] == 1
    assert interruption["longest"] == {
        "from_epoch_s": raw["samples"][63]["epoch_s"],
        "to_epoch_s": raw["samples"][65]["epoch_s"],
        "seconds": 60,
    }

    def export(fmt):
        stream = io.StringIO()
        export_window(backup, selection, None, None, now, stream, cube_id=cube, boot=boot,
                      output_format=fmt, controller_alias="Shelf")
        payload = stream.getvalue()
        assert cube not in payload and boot not in payload
        return payload.splitlines()

    rows = [json.loads(line) for line in export("jsonl")]
    cells = list(csv.DictReader(export("csv")))
    assert len(rows) == len(cells) == len(raw["samples"]) == 120
    measured_times = []
    for i, sample in enumerate(raw["samples"]):
        row, cell = rows[i], cells[i]
        value = raw["series"][0]["values"][i]
        assert row["controller"] == cell["controller"] == "Shelf"
        assert row["epoch_s"] == sample["epoch_s"] == int(cell["epoch_s"])
        assert row["uptime_ms"] == sample["uptime_ms"] == int(cell["uptime_ms"])
        assert row.get("sample_age_ms") == raw["series"][0]["sample_age_ms"][i]
        assert row["value"] == value
        if value is None:
            assert cell["value"] == cell["sample_age_ms"] == ""
        else:
            assert float(cell["value"]) == value and int(cell["sample_age_ms"]) == row["sample_age_ms"]
            measured_times.append(sample["epoch_s"] * 10**9)

    # Line protocol omits the gap. Verify its position against the checkpoint.
    lines = export("influx")
    assert len(lines) == 119 and all("controller=Shelf," in line for line in lines)
    assert [int(line.rsplit(" ", 1)[1]) for line in lines] == measured_times
    print("History checkpoint: fresh process, import, retry, inspection, backup and three exports passed "
          "(119 readings, 1 gap)")
