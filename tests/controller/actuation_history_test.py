"""Exercise the read-only actuator transition analysis with synthetic live history."""

from http.server import BaseHTTPRequestHandler, HTTPServer
from threading import Thread
import csv
import io
import json
from pathlib import Path
import subprocess
import sqlite3
from contextlib import closing
from unittest.mock import patch
import sys
import tempfile
import time
import unittest


ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))
from compare_actuation_history import compare_history
from export_history_influx import export_history
from archive_history import backup_archive, configure, export_window, ingest, prune, pull
from record_soak import FOUNDER_OUTPUT_IDS, UINT32_MAX


SENSOR = "SHT4x@ch3/0x44"
QUANTITY = "climate.temperature_c"
OUTPUT = "OUT12_1"


def snapshot(first_tick=0):
    return {
        "volatile": True, "interval_s": 30,
        "samples": [{"uptime_ms": (first_tick + i * 30_000) & UINT32_MAX, "epoch_s": None} for i in range(11)],
        "series": [
            {"source": SENSOR, "signal": QUANTITY, "kind": "sensor", "unit": "C",
             "values": [18, 19, 20, 21, 20, 22, 23, 24, 25, 24, 25]},
            *({"source": port, "signal": "actuation.percent", "kind": "output", "unit": "%",
               "values": [0] * 5 + [50] * 6 if port == OUTPUT else [0] * 11}
              for port in sorted(FOUNDER_OUTPUT_IDS)),
        ],
    }


class ActuationHistoryTest(unittest.TestCase):
    def test_backup_checks_size_before_copy_and_pins_wal_snapshot(self):
        with tempfile.TemporaryDirectory() as directory:
            live, saved = (Path(directory) / name for name in ("live.sqlite", "saved.sqlite"))
            configure(live, "board1", 1, 0, max_kib=256)
            connect = sqlite3.connect

            class Source(sqlite3.Connection):
                def backup(source, destination, **options):
                    # A second connection commits after preflight and before the first page.
                    with closing(connect(live)) as writer, writer:
                        writer.execute("UPDATE settings SET days=2")
                    super().backup(destination, **options)

            def open_database(path, **options):
                if options.get("uri"):
                    options["factory"] = Source
                return connect(path, **options)

            with closing(connect(live)) as db:
                self.assertEqual(db.execute("PRAGMA journal_mode=WAL").fetchone()[0], "wal")
            with patch("archive_history.sqlite3.connect", side_effect=open_database):
                self.assertEqual(backup_archive(live, saved, 0)["retention_days"], 1)
            with closing(connect(live)) as db, db:
                self.assertEqual(db.execute("SELECT days FROM settings").fetchone()[0], 2)
                db.execute("UPDATE settings SET max_kib=1")
            with patch("archive_history.sqlite3.connect", side_effect=open_database), patch.object(
                    Source, "backup", side_effect=AssertionError("Oversized source reached the copy")):
                with self.assertRaisesRegex(ValueError, "exceeds"):
                    backup_archive(live, saved.with_suffix(".new"), 0)
            self.assertFalse(saved.with_suffix(".new").exists())

    def test_archive_backup_reads_committed_wal_and_preserves_source_retention(self):
        now = int(time.time())
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            live, saved, fixture = root / "live.sqlite", root / "saved.sqlite", root / "input.json"
            configure(live, "board1", 1, now, max_kib=256)
            history = snapshot(50)
            history["capture"] = {"cube_id": "grova-core-001122334455", "boot_session_id": "01"*8}
            history["samples"][0]["epoch_s"] = now - 86400
            history["samples"][1]["epoch_s"] = now
            history["series"][0]["sample_age_ms"] = [90] * 11
            fixture.write_text(json.dumps(history), encoding="utf-8")
            ingest(live, fixture, "board1", [(SENSOR,QUANTITY)], now)
            with closing(sqlite3.connect(live)) as writer:
                self.assertEqual(writer.execute("PRAGMA journal_mode=WAL").fetchone()[0], "wal")
                writer.execute("UPDATE points SET source='expired-private-probe' WHERE epoch<?", (now,))
                writer.execute("UPDATE points SET value=19 WHERE epoch=?", (now,))
                writer.commit()
                writer.execute("UPDATE points SET value=999 WHERE epoch=?", (now,))
                result = backup_archive(live, saved, now+1)
                writer.rollback()
                self.assertEqual(writer.execute("SELECT count(*) FROM points").fetchone()[0], 2)
            self.assertEqual(result, {"archive_version":4, "controller":"board1", "retention_days":1,
                                      "points":1, "expired_points":1, "max_kib":256})
            self.assertNotIn(b"expired-private-probe", saved.read_bytes())
            with closing(sqlite3.connect(saved)) as reader:
                self.assertEqual(reader.execute("PRAGMA journal_mode").fetchone()[0], "delete")
            out = io.StringIO()
            export_window(saved, [(SENSOR,QUANTITY)], None,None,now+1,out)
            row = json.loads(out.getvalue())
            self.assertEqual((row["value"], row["sample_age_ms"], row["boot_session_id"]), (19,90,"01"*8))
            self.assertEqual(prune(saved, now+86401)["expired_points"], 1)

    def test_backup_rejects_retained_unreadable_points(self):
        with tempfile.TemporaryDirectory() as directory:
            live, target = (Path(directory) / name for name in ("live.sqlite", "saved.sqlite"))
            configure(live, "board1", 1, 100_000)
            with closing(sqlite3.connect(live)) as db:
                for changes in ({"uptime": -1}, {"value": "bad"}, {"source": ""}, {"unit": ""},
                                {"cube_id": "grova-core-001122334455", "boot_session_id": None}):
                    point = dict(epoch=99_000, source=SENSOR, signal=QUANTITY, unit="C", kind="sensor",
                                 uptime=15, value=None, sample_age_ms=None, cube_id=None, boot_session_id=None)
                    point.update(changes)
                    with db:
                        db.execute("DELETE FROM points")
                        db.execute("INSERT INTO points VALUES(?,?,?,?,?,?,?,?,?,?)", tuple(point.values()))
                    self.assertEqual(db.execute("PRAGMA integrity_check").fetchone(), ("ok",))
                    with self.subTest(changes=changes), self.assertRaises(ValueError):
                        backup_archive(live, target, 100_000)
                    self.assertFalse(target.exists())
                with db:
                    db.execute("UPDATE points SET epoch=1")
                result = backup_archive(live, target, 100_000)
                self.assertEqual((result["points"], result["expired_points"]), (0, 1))
                self.assertEqual(db.execute("SELECT count(*) FROM points").fetchone(), (1,))

    def test_archive_backup_rejects_collisions_and_damaged_settings(self):
        now = int(time.time())
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            live, target = root/"live.sqlite", root/"backup.sqlite"
            configure(live, "board1", 30, now)
            for name in ("live.sqlite", "live.sqlite-journal", "live.sqlite-wal", "live.sqlite-shm"):
                with self.subTest(name=name), self.assertRaises(ValueError):
                    backup_archive(live, root/name, now)
            target.write_bytes(b"original")
            with self.assertRaises(ValueError):
                backup_archive(live,target,now)
            self.assertEqual(target.read_bytes(), b"original")
            target.unlink()
            sidecar = root/"backup.sqlite-wal"
            sidecar.write_bytes(b"stale")
            with self.assertRaises(ValueError):
                backup_archive(live,target,now)
            self.assertFalse(target.exists())
            sidecar.unlink()
            with closing(sqlite3.connect(live)) as db, db:
                db.execute("UPDATE settings SET days=0")
            result = subprocess.run([sys.executable, ROOT/"tools/archive_history.py", "backup", live, target],
                                    capture_output=True, text=True)
            self.assertEqual(result.returncode, 1)
            self.assertFalse(target.exists())
            self.assertEqual(list(root.glob(".grova-backup-*")), [])

    def test_archive_influx_export_respects_retention_identity_and_missing_values(self):
        now = int(time.time())
        board, boot = "grova-core-001122334455", "01" * 8
        history = snapshot(50)
        key = (SENSOR, QUANTITY)
        series = history["series"][0]
        series["values"][:4] = [0, None, 21, 22]
        series["sample_age_ms"] = [90, None] + [0] * 9
        with tempfile.TemporaryDirectory() as directory:
            archive, source = Path(directory) / "board.sqlite", Path(directory) / "live.json"
            configure(archive, "board 1", 1, now)

            def store():
                source.write_text(json.dumps(history), encoding="utf-8")
                ingest(archive, source, "board 1", [key], now)

            history["samples"][3]["epoch_s"] = now - 10
            store()  # A legacy snapshot with no boot identity.
            history["capture"] = {"cube_id": board, "boot_session_id": boot}
            for i in range(3):
                history["samples"][i]["epoch_s"] = now - 100 + 30 * i
            store()
            args = [sys.executable, str(ROOT / "tools/archive_history.py"), "export", str(archive), "--series", *key]

            def export(*extra):
                return subprocess.run([*args, *extra], capture_output=True, text=True, check=True).stdout.splitlines()

            self.assertEqual(len(export()), 4)
            lines = export("--format", "influx")
            self.assertEqual(len(lines), 3)
            self.assertIn(r"controller=board\ 1", lines[0])
            self.assertIn("value=0.0,uptime_ms=50i,sample_age_ms=90i,sampled_at_ms=4294967256i", lines[0])
            self.assertIn(f'cube_id="{board}",boot_session_id="{boot}"', lines[0])
            self.assertTrue(lines[0].endswith(f" {(now - 100) * 10**9}"))
            self.assertNotIn("cube_id", lines[-1])
            destination = archive.with_suffix(".export")
            for fmt in ("influx", "jsonl", "csv"):
                self.assertEqual(export("--format", fmt, "--output", str(destination)), [])
                self.assertEqual(destination.read_bytes(), ("\n".join(export("--format", fmt)) + "\n").encode())
            self.assertEqual(export("--format", "influx", "--cube-id", board, "--boot", boot,
                                    "--from-epoch", str(now-100), "--until-epoch", str(now-40)), lines[:1])
            rows = list(csv.DictReader(export("--format", "csv")))
            self.assertEqual([r["value"] for r in rows], ["0.0", "", "21.0", "22.0"])
            self.assertEqual([r["sample_age_ms"] for r in rows], ["90", "", "0", "0"])
            self.assertEqual(rows[0]["sampled_at_ms"], "4294967256")
            self.assertEqual((rows[1]["cube_id"], rows[1]["boot_session_id"]), (board, boot))
            self.assertEqual((rows[-1]["cube_id"], rows[-1]["boot_session_id"]), ("", ""))
            expired = io.StringIO()
            export_window(archive, [key], None, None, now + 86400, expired, output_format="influx")
            self.assertEqual(expired.getvalue(), "")

    def test_archive_file_export_preserves_existing_result_on_failure(self):
        with tempfile.TemporaryDirectory() as directory:
            archive = Path(directory) / "board.sqlite"
            destination = archive.with_suffix(".jsonl")
            now = 1700001000
            configure(archive, "board", 1, now)
            saved = archive.read_bytes()
            destination.write_bytes(b"previous result")
            def export(target):
                export_window(archive, [(SENSOR, QUANTITY)], None, None, now, target)

            for operation in ("fsync", "replace"):
                with patch("archive_history.os." + operation, side_effect=OSError("disk unavailable")):
                    with self.assertRaisesRegex(OSError, "disk unavailable"):
                        export(destination)
                self.assertEqual(destination.read_bytes(), b"previous result")
                self.assertEqual(set(Path(directory).iterdir()), {archive, destination})
            for suffix in ("", "-wal", "-shm", "-journal"):
                with self.subTest(suffix=suffix), self.assertRaisesRegex(ValueError, "separate"):
                    export(Path(str(archive) + suffix))
            self.assertEqual(archive.read_bytes(), saved)
            export(destination)
            self.assertEqual(destination.read_bytes(), b"")

    def test_csv_quotes_text_and_keeps_negative_readings_numeric(self):
        now = 1700001000
        history = snapshot()
        history["samples"][0]["epoch_s"] = now
        key = ('Gewächshaus, "West"', QUANTITY)
        history["series"][0]["source"] = key[0]
        history["series"][0]["values"][0] = -1.25
        with tempfile.TemporaryDirectory() as directory:
            path, src = Path(directory) / "board.sqlite", Path(directory) / "history.json"
            src.write_text(json.dumps(history))
            configure(path, "  =1+1", 1, now)
            ingest(path, src, "  =1+1", [key], now)
            out = io.StringIO()
            export_window(path, [key], None, None, now, out, output_format="csv")
            out.seek(0)
            row, = csv.DictReader(out, quoting=csv.QUOTE_NONNUMERIC)
            self.assertEqual(row["source"], key[0])
            self.assertEqual(row["controller"], "'  =1+1")
            self.assertEqual(row["value"], -1.25)
            self.assertEqual(row["epoch_s"], now)
            self.assertEqual(row["sample_age_ms"], "")

    def test_process_exit_before_file_export_publication(self):
        now = int(time.time())
        with tempfile.TemporaryDirectory() as directory:
            archive = Path(directory) / "board.sqlite"
            destination = archive.with_suffix(".jsonl")
            source = archive.with_suffix(".json")
            configure(archive, "board", 1, now)
            history = snapshot()
            history["samples"][0]["epoch_s"] = now
            source.write_text(json.dumps(history))
            ingest(archive, source, "board", [(SENSOR, QUANTITY)], now)
            destination.write_bytes(b"previous result")
            arguments = ["export", str(archive), "--series", SENSOR, QUANTITY, "--output", str(destination)]
            script = ("import os,archive_history; "
                      "archive_history.os.fsync=lambda fd: os._exit(73); archive_history.main()")
            stopped = subprocess.run([sys.executable, "-c", script, *arguments], cwd=ROOT / "tools", capture_output=True)
            self.assertEqual(stopped.returncode, 73, stopped.stderr)
            self.assertEqual(destination.read_bytes(), b"previous result")
            staged, = Path(directory).glob(".grova-export-*")
            self.assertEqual(json.loads(staged.read_text())["value"], 18)
            subprocess.run([sys.executable, ROOT / "tools/archive_history.py", *arguments], check=True)
            self.assertEqual(destination.read_bytes(), staged.read_bytes())

    def test_archive_multi_series_export_matches_ordered_single_series(self):
        now = 1700001000
        board, boot = "grova-core-001122334455", "01" * 8
        keys = [(SENSOR, QUANTITY), (OUTPUT, "actuation.percent")]
        history = snapshot()
        history["capture"] = {"cube_id": board, "boot_session_id": boot}
        history["series"][0]["values"][2] = None
        for i, sample in enumerate(history["samples"]):
            sample["epoch_s"] = now - 300 + i * 30
        with tempfile.TemporaryDirectory() as directory:
            archive, src = Path(directory) / "board.sqlite", Path(directory) / "snapshot.json"
            configure(archive, "board", 2, now)
            src.write_text(json.dumps(history), encoding="utf-8")
            ingest(archive, src, "board", keys, now)
            saved = archive.read_bytes()
            def export(selection, fmt, session):
                output = io.StringIO()
                export_window(archive, selection, now - 270, now - 150, now, output,
                              cube_id=board, boot=session, output_format=fmt)
                return output.getvalue()
            selection = [keys[1], ("absent", QUANTITY), keys[0], keys[1]]
            for fmt in ("jsonl", "influx"):
                expected = export([keys[1]], fmt, boot) + export([keys[0]], fmt, boot)
                self.assertEqual(len(expected.splitlines()), 8 if fmt == "jsonl" else 7)
                self.assertEqual(export(selection, fmt, boot), expected)
                self.assertEqual(export(selection, fmt, "02" * 8), "")
            rows = list(csv.DictReader(io.StringIO(export(selection, "csv", boot))))
            self.assertEqual([r["source"] for r in rows], [OUTPUT]*4 + [SENSOR]*4)
            self.assertEqual([int(r["epoch_s"]) for r in rows], [now - i for i in (270, 240, 210, 180)] * 2)
            self.assertEqual(rows[5]["value"], "")
            self.assertEqual(export(selection, "csv", "02" * 8), "")
            self.assertEqual(archive.read_bytes(), saved)

    def test_selected_influx_series_preserves_zeros_gaps_and_clock_wrap(self):
        history = snapshot(UINT32_MAX - 15000)
        for i, sample in enumerate(history["samples"][1:]):
            sample["epoch_s"] = 1700000000 + i * 30
        row = history["series"][0]
        row["values"][1:4] = [0, None, -1.25]
        row["source"] = "selected =,"
        with tempfile.TemporaryDirectory() as directory:
            src, out = Path(directory) / "history.json", Path(directory) / "points.lp"
            src.write_text(json.dumps(history), encoding="utf-8")
            result = export_history(src, out, "board1", [(row["source"], QUANTITY)])
            self.assertEqual(result, {"series": 1, "written_points": 9, "undated_samples": 1,
                                      "missing_values_at_dated_samples": 1})
            lines = out.read_text().splitlines()
            self.assertEqual(lines[0], r"grova_history,controller=board1,signal=climate.temperature_c,"
                             r"source=selected\ \=\,,unit=C value=0,uptime_ms=14999i 1700000000000000000")
            self.assertIn("value=-1.25", lines[1])
            self.assertNotIn(OUTPUT, out.read_text())

    def test_direct_export_requires_explicit_identity_disclosure(self):
        history = snapshot()
        history["samples"][0]["epoch_s"] = 1700000000
        cube, boot = "grova-core-001122334455", "0123456789abcdef"
        with tempfile.TemporaryDirectory() as directory:
            src, out = Path(directory) / "history.json", Path(directory) / "points.lp"
            args = (src, out, "alias", [(SENSOR, QUANTITY)])
            src.write_text(json.dumps(history))
            out.write_bytes(b"previous")
            with self.assertRaisesRegex(ValueError, "identified snapshot"):
                export_history(*args, include_identity=True)
            self.assertEqual(out.read_bytes(), b"previous")
            history["capture"] = {"cube_id": cube, "boot_session_id": boot}
            src.write_text(json.dumps(history))
            export_history(*args, cube_id=cube, boot=boot)
            self.assertNotIn(cube, out.read_text())
            self.assertNotIn(boot, out.read_text())
            export_history(*args, include_identity=True)
            self.assertIn(f',cube_id="{cube}",boot_session_id="{boot}" ', out.read_text())

    def test_invalid_history_export_preserves_existing_file(self):
        history = snapshot()
        with tempfile.TemporaryDirectory() as directory:
            src, out = Path(directory) / "history.json", Path(directory) / "points.lp"
            out.write_bytes(b"prior")
            for epochs in ((None, None), (1700000000, 1700000000), (True, 1700000030)):
                for sample, epoch in zip(history["samples"], epochs):
                    sample["epoch_s"] = epoch
                src.write_text(json.dumps(history), encoding="utf-8")
                with self.assertRaises(ValueError):
                    export_history(src, out, "board1", [(SENSOR, QUANTITY)])
                self.assertEqual(out.read_bytes(), b"prior")
            self.assertEqual(set(Path(directory).iterdir()), {src, out})

    def test_live_archive_pull_uses_one_pinned_read_and_rolls_back_failures(self):
        cube = "grova-core-001122334455"
        boot = "0123456789abcdef"
        history = snapshot()
        history["capture"] = {"cube_id": cube, "boot_session_id": boot}
        for i, sample in enumerate(history["samples"]):
            sample["epoch_s"] = 1700000000 + i * 30
        requests = []
        class Fixture(BaseHTTPRequestHandler):
            def do_GET(self):
                requests.append(self.path)
                body = json.dumps(history).encode()
                self.send_response(200)
                self.send_header("Content-Length", str(len(body) + int(self.server.short)))
                self.end_headers()
                self.wfile.write(body)

            def log_message(self, *args):
                pass

        with HTTPServer(("127.0.0.1", 0), Fixture) as server, tempfile.TemporaryDirectory() as root:
            server.short = False
            thread = Thread(target=server.serve_forever, daemon=True)
            thread.start()
            try:
                path = Path(root) / "history.sqlite"
                origin = f"http://127.0.0.1:{server.server_port}"
                configure(path, cube, 7, 1700001000)
                with patch("archive_history.time.time", return_value=1700001000):
                    def read():
                        return pull(path, origin, cube, [(SENSOR, QUANTITY)], boot)
                    self.assertEqual(read()["inserted"], 11)
                    self.assertEqual(read()["existing"], 11)
                    history["capture"]["boot_session_id"] = "f" * 16
                    with self.assertRaisesRegex(ValueError, "identity"):
                        read()
                    history["capture"]["boot_session_id"] = boot
                    server.short = True
                    with self.assertRaises(ValueError):
                        read()
                    server.short = False
                    with self.assertRaisesRegex(ValueError, "between 1 and"):
                        pull(path, origin, cube, [], sample_ages=True)
                    self.assertEqual(requests, ["/api/v1/history?identity=1"] * 4)
                    def read_ages():
                        return pull(path, origin, cube, [(SENSOR, QUANTITY)], boot, sample_ages=True)
                    with self.assertRaisesRegex(ValueError, "requested sensor series"):
                        read_ages()
                    history["series"] = history["series"][:1]
                    history["series"][0]["sample_age_ms"] = [75] * 11
                    self.assertEqual(read_ages()["timing_added"], 11)
                    self.assertEqual(read_ages()["timing_added"], 0)
                    self.assertEqual(requests[-1], "/api/v1/history?identity=1&sample_ages=1&source=SHT4x%40ch3%2F0x44&signal=climate.temperature_c")
                with closing(sqlite3.connect(path)) as db:
                    self.assertEqual(db.execute("SELECT count(*) FROM points").fetchone(), (11,))
            finally:
                server.shutdown()
                thread.join()

    def test_pull_multiple_sensor_ages_pins_boot_and_commits_shifted_windows_together(self):
        cube, boot = "grova-core-001122334455", "0123456789abcdef"
        now = 1700001000
        other = "SHT4x@ch2/0x44"
        keys = [(SENSOR, QUANTITY), (other, QUANTITY)]
        def response(source, offset, ages):
            history = snapshot(offset * 30000)
            history["capture"] = {"cube_id": cube, "boot_session_id": boot}
            history["series"] = history["series"][:1]
            row = history["series"][0]
            row.update(source=source, sample_age_ms=[ages] * 11)
            for i, sample in enumerate(history["samples"]):
                sample["epoch_s"] = now - 600 + (offset + i) * 30
            return history

        a, b = response(SENSOR, 0, 20), response(other, 1, 45)
        a["series"][0]["values"][1] = a["series"][0]["sample_age_ms"][1] = None
        with tempfile.TemporaryDirectory() as root, patch("archive_history.time.time", return_value=now):
            path = Path(root) / "live.sqlite"
            configure(path, cube, 7, now)
            def read(second):
                with patch("archive_history.request_json", side_effect=[a, second]) as get:
                    result = pull(path, "fixture", cube, keys + keys, sample_ages=True)
                    self.assertEqual([call.kwargs["history_series"] for call in get.call_args_list], keys)
                    return result
            with patch("archive_history.request_json", side_effect=AssertionError("Unexpected request")):
                with self.assertRaisesRegex(ValueError, "between 1 and"):
                    pull(path, "fixture", cube, [(str(i), QUANTITY) for i in range(65)], sample_ages=True)
            with self.assertRaisesRegex(ValueError, "identity"):
                read(dict(b, capture=dict(b["capture"], boot_session_id="f" * 16)))
            with self.assertRaisesRegex(ValueError, "requested sensor"):
                read(a)
            b["samples"][0]["epoch_s"] += 1
            with self.assertRaisesRegex(ValueError, "shared capture"):
                read(b)
            b["samples"][0]["epoch_s"] -= 1
            # A shared ring capture cannot have two different predecessors
            # or successors, even when each timestamp is individually valid.
            for index in (0, 9):
                sample = b["samples"][index]
                with self.subTest(index=index), patch.dict(sample, uptime_ms=sample["uptime_ms"] + 1000,
                                                           epoch_s=sample["epoch_s"] + 1):
                    with self.assertRaisesRegex(ValueError, "capture sequence"):
                        read(b)
            epoch = b["samples"][-1]["epoch_s"]
            b["samples"][-1]["epoch_s"] = a["samples"][0]["epoch_s"]
            with self.assertRaisesRegex(ValueError, "distinct capture uptimes"):
                read(b)
            b["samples"][-1]["epoch_s"] = now + 1
            with self.assertRaisesRegex(ValueError, "future"):
                read(b)
            with closing(sqlite3.connect(path)) as db:
                self.assertEqual(db.execute("SELECT count(*) FROM points").fetchone(), (0,))
            b["samples"][-1]["epoch_s"] = epoch
            self.assertEqual(read(b)["inserted"], 22)
            self.assertEqual(read(b)["existing"], 22)
            with closing(sqlite3.connect(path)) as db:
                rows = db.execute("SELECT source,value,sample_age_ms,unit,epoch FROM points "
                                  "WHERE uptime=30000 ORDER BY source").fetchall()
                self.assertEqual(rows, [(other, 18, 45, "C", now - 570), (SENSOR, None, None, "C", now - 570)])

    def test_separate_pulls_cannot_assign_one_epoch_to_two_ticks_in_the_same_boot(self):
        cube, boot = "grova-core-001122334455", "0123456789abcdef"
        now = 1700001000
        oldest = now - 86400
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "live.sqlite"
            configure(path, cube, 1, now)

            def read(data, clock, session=boot):
                data["capture"] = {"cube_id": cube, "boot_session_id": session}
                row = data["series"][0]
                with patch("archive_history.time.time", return_value=clock), patch(
                        "archive_history.request_json", return_value=data):
                    return pull(path, "fixture", cube, [(row["source"], row["signal"])], sample_ages=True)

            original = snapshot(UINT32_MAX - 60000)
            original["series"] = original["series"][:1]
            original["series"][0]["sample_age_ms"] = [10] * 11
            original["samples"][0]["epoch_s"] = oldest
            original["samples"][2]["epoch_s"] = oldest + 60
            self.assertEqual(read(original, now)["inserted"], 2)

            later = snapshot(UINT32_MAX)
            later["series"] = [dict(later["series"][0], signal="climate.humidity_pct",
                                    unit="%", sample_age_ms=[10] * 11)]
            later["samples"][0]["epoch_s"] = oldest + 30
            later["samples"][1]["epoch_s"] = oldest + 60
            with self.assertRaisesRegex(ValueError, "distinct capture uptimes"):
                read(later, now + 1)
            # Expiry and the first humidity point must both roll back.
            with closing(sqlite3.connect(path)) as db:
                self.assertEqual(db.execute("SELECT epoch,signal FROM points ORDER BY epoch").fetchall(),
                                 [(oldest, QUANTITY), (oldest + 60, QUANTITY)])
            self.assertEqual(read(later, now + 1, "ab"*8)["inserted"], 2)

    def test_archive_replay_persisted_retention_and_conflict_rollback(self):
        now = 1700000000
        history = snapshot()
        for i, sample in enumerate(history["samples"]):
            sample["epoch_s"] = now - 86400 + (i - 1) * 30
        history["series"][0]["values"][1:3] = [None, 0]
        with tempfile.TemporaryDirectory() as directory:
            directory = Path(directory)
            src, archive = directory / "sample.json", directory / "archive.sqlite"
            configure(archive, "board", 1, now)
            def record(data, keys=((SENSOR, QUANTITY),)):
                src.write_text(json.dumps(data), encoding="utf-8")
                return ingest(archive, src, "board", keys, now)
            result = record(history)
            self.assertEqual((result["inserted"], result["outside_retention"]), (10, 1))
            self.assertEqual(record(history)["existing"], 10)
            history["series"][0]["values"][3] = -99
            with self.assertRaisesRegex(ValueError, "Conflicting"):
                record(history, ((OUTPUT, "actuation.percent"), (SENSOR, QUANTITY)))
            with closing(sqlite3.connect(archive)) as db:
                self.assertEqual(db.execute("SELECT count(*) FROM points").fetchone(), (10,))
                self.assertEqual(db.execute("SELECT value FROM points ORDER BY epoch LIMIT 2").fetchall(),
                                 [(None,), (0.0,)])
            exported = io.StringIO()
            export_window(archive, [(SENSOR, QUANTITY)], now - 86400, now - 86400 + 31, now, exported)
            rows = [json.loads(line) for line in exported.getvalue().splitlines()]
            self.assertEqual([row["value"] for row in rows], [None, 0.0])
            self.assertEqual(rows[0]["source"], SENSOR)
            expired = io.StringIO()
            export_window(archive, [(SENSOR, QUANTITY)], None, now - 86400 + 30, now + 30, expired)
            self.assertEqual(expired.getvalue(), "")
            self.assertEqual(prune(archive, now + 30)["expired_points"], 1)
            with self.assertRaisesRegex(ValueError, "label"):
                configure(archive, "another-board", 30, now)
            self.assertEqual(prune(archive, now + 86401)["expired_points"], 9)

    def test_measured_ages_migrate_enrich_and_reject_conflicts_atomically(self):
        now = 1700000000
        keys = [(SENSOR, QUANTITY)]
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            archive, src, wire = root / "v1.sqlite", root / "live.json", root / "points.lp"
            with closing(sqlite3.connect(archive)) as db, db:
                db.executescript("""
                    PRAGMA application_id=0x47524831;
                    PRAGMA user_version=1;
                    CREATE TABLE settings(id INTEGER PRIMARY KEY,controller TEXT NOT NULL,days INTEGER NOT NULL);
                    INSERT INTO settings VALUES(1,'board',1);
                    CREATE TABLE points(epoch INTEGER NOT NULL,source TEXT NOT NULL,signal TEXT NOT NULL,
                      unit TEXT NOT NULL,kind TEXT NOT NULL,uptime INTEGER NOT NULL,value REAL,
                      PRIMARY KEY(epoch,source,signal)) WITHOUT ROWID;
                """)
                db.execute("INSERT INTO points VALUES(?,?,?,?,?,?,?)", (now-1, SENSOR, QUANTITY, "C", "sensor", 50, 18))
            def export():
                out = io.StringIO()
                export_window(archive, keys, None, None, now, out)
                return [json.loads(line) for line in out.getvalue().splitlines()]
            self.assertNotIn("sample_age_ms", export()[0])
            history = snapshot(50)
            history["samples"][0]["epoch_s"] = now-1
            history["samples"][1]["epoch_s"] = now
            row = history["series"][0]
            row["sample_age_ms"] = [123, 0] + [None] * 9
            def record():
                src.write_text(json.dumps(history), encoding="utf-8")
                return ingest(archive, src, "board", keys, now)
            row["values"][0] = 19
            with self.assertRaisesRegex(ValueError, "Conflicting"):
                record()
            with closing(sqlite3.connect(archive)) as db:
                self.assertEqual(db.execute("PRAGMA user_version").fetchone(), (1,))
            row["values"][0] = 18
            result = record()
            self.assertEqual((result["timing_added"], result["existing"], result["inserted"]), (1, 1, 1))
            self.assertEqual([p["sample_age_ms"] for p in export()], [123, 0])
            self.assertEqual(export()[0]["sampled_at_ms"], (50 - 123) & UINT32_MAX)
            export_history(src, wire, "board", keys)
            self.assertIn("sample_age_ms=123i,sampled_at_ms=4294967223i", wire.read_text())
            row["sample_age_ms"][0] = 124
            with self.assertRaisesRegex(ValueError, "Conflicting"):
                record()
            self.assertEqual(export()[0]["sample_age_ms"], 123)
            del row["sample_age_ms"]
            self.assertEqual(record()["timing_added"], 0)
            self.assertEqual([p["sample_age_ms"] for p in export()], [123, 0])
            for invalid in [[True] * 11, [10000] * 11, [], None]:
                row["sample_age_ms"] = invalid
                with self.assertRaisesRegex(ValueError, "ages"):
                    record()
            row["sample_age_ms"] = [0] * 11
            row["values"][0] = None
            with self.assertRaisesRegex(ValueError, "ages"):
                record()

    def test_boot_provenance_survives_migration_restart_and_conflicting_replay(self):
        now = 1700001000
        history = snapshot()
        board, boot = "grova-core-001122334455", "01" * 8
        keys = [(SENSOR, QUANTITY)]
        with tempfile.TemporaryDirectory() as directory:
            archive, src = Path(directory) / "v2.sqlite", Path(directory) / "sample.json"
            with closing(sqlite3.connect(archive)) as db, db:
                db.executescript("""
                    PRAGMA application_id=0x47524831;
                    PRAGMA user_version=2;
                    CREATE TABLE settings(id INTEGER PRIMARY KEY,controller TEXT NOT NULL,days INTEGER NOT NULL);
                    INSERT INTO settings VALUES(1,'board',2);
                    CREATE TABLE points(epoch INTEGER,source TEXT,signal TEXT,unit TEXT,kind TEXT,uptime INTEGER,
                        value REAL,sample_age_ms INTEGER, PRIMARY KEY(epoch,source,signal)) WITHOUT ROWID;
                """)
                db.execute("INSERT INTO points VALUES(?,?,?,?,?,?,?,?)",
                           (now-60, SENSOR, QUANTITY, "C", "sensor", 1000, 18, 40))

            def export(**identity):
                output = io.StringIO()
                export_window(archive, keys, None, None, now, output, **identity)
                return [json.loads(line) for line in output.getvalue().splitlines()]

            def store():
                src.write_text(json.dumps(history), encoding="utf-8")
                return ingest(archive, src, "board", keys, now)

            self.assertEqual(export()[0]["sample_age_ms"], 40)
            self.assertEqual(export(cube_id=board), [])
            with self.assertRaisesRegex(ValueError, "controller identity"):
                export(boot=boot)
            with self.assertRaisesRegex(ValueError, "controller identity"):
                export(cube_id="board")
            with self.assertRaisesRegex(ValueError, "boot session"):
                export(cube_id=board, boot="old")
            history["samples"][0]["epoch_s"] = now
            history["capture"] = {"cube_id": board, "boot_session_id": boot}
            self.assertEqual(store()["inserted"], 1)
            before = export()
            self.assertNotIn("boot_session_id", before[0])
            self.assertEqual((before[1]["cube_id"], before[1]["boot_session_id"]), (board, boot))
            self.assertEqual(store()["existing"], 1)
            for wrong in ({"boot_session_id": "02" * 8}, {"cube_id": "grova-core-001122334456"}):
                history["capture"] = {"cube_id": board, "boot_session_id": boot, **wrong}
                with self.assertRaisesRegex(ValueError, "Conflicting controller or boot"):
                    store()
                self.assertEqual(export(), before)
            history["samples"][0]["epoch_s"] = now - 10
            history["capture"] = {"cube_id": board, "boot_session_id": "02" * 8}
            self.assertEqual(store()["inserted"], 1)
            history["samples"][0]["epoch_s"] = now - 5
            history["capture"] = {"cube_id": "grova-core-001122334456", "boot_session_id": boot}
            self.assertEqual(store()["inserted"], 1)
            self.assertEqual(len(export()), 4)
            self.assertEqual([p["epoch_s"] for p in export(cube_id=board)], [now - 10, now])
            self.assertEqual(export(cube_id=board, boot=boot), [before[1]])
            self.assertEqual(export(cube_id=board, boot="03" * 8), [])

    def test_controller_alias_applies_after_identity_filters_in_all_formats(self):
        now = int(time.time())
        board, boot = "grova-core-001122334455", "ab" * 8
        key = (SENSOR, QUANTITY)
        with tempfile.TemporaryDirectory() as directory:
            archive, src = Path(directory) / "board.sqlite", Path(directory) / "live.json"
            configure(archive, board, 1, now)
            for i, (cube, session) in enumerate(((board, boot), (board, "cd" * 8), ("grova-core-112233445566", boot))):
                history = snapshot()
                history["capture"] = {"cube_id": cube, "boot_session_id": session}
                history["samples"][i]["epoch_s"] = now - 90 + 30 * i
                history["series"][0]["sample_age_ms"] = [0] * 11
                src.write_text(json.dumps(history))
                ingest(archive, src, board, [key], now)

            def export(fmt):
                args = [sys.executable, str(ROOT / "tools/archive_history.py"), "export", str(archive),
                        "--series", *key, "--format", fmt, "--controller-alias", "Shelf 2",
                        "--cube-id", board, "--boot", boot]
                result = subprocess.check_output(args, text=True)
                self.assertNotIn(board, result)
                self.assertNotIn(boot, result)
                return result.splitlines()

            original = io.StringIO()
            export_window(archive, [key], None, None, now, original, cube_id=board, boot=boot)
            expected = json.loads(original.getvalue())
            self.assertEqual(expected["controller"], board)
            self.assertEqual((expected.pop("cube_id"), expected.pop("boot_session_id")), (board, boot))
            expected["controller"] = "Shelf 2"
            self.assertEqual([json.loads(line) for line in export("jsonl")], [expected])
            row, = csv.DictReader(export("csv"))
            self.assertEqual((row["controller"], row["cube_id"], row["boot_session_id"]), ("Shelf 2", "", ""))
            self.assertEqual(row["epoch_s"], str(now - 90))
            line, = export("influx")
            self.assertIn(r"controller=Shelf\ 2,", line)
            self.assertNotIn("cube_id", line)
            self.assertNotIn("boot_session_id", line)
            self.assertTrue(line.endswith(f" {(now - 90) * 10**9}"))
            after = io.StringIO()
            export_window(archive, [key], None, None, now, after, cube_id=board, boot=boot)
            self.assertEqual(after.getvalue(), original.getvalue())

    def test_invalid_export_alias_preserves_existing_file(self):
        with tempfile.TemporaryDirectory() as directory:
            archive, destination = Path(directory) / "board.sqlite", Path(directory) / "readings.csv"
            configure(archive, "board", 1, 0)
            destination.write_text("previous")
            for alias in ("", "  ", "bad\n", "ä" * 65):
                with self.subTest(alias=alias), self.assertRaisesRegex(ValueError, "controller"):
                    export_window(archive, [(SENSOR, QUANTITY)], None, None, 0, destination,
                                  output_format="csv", controller_alias=alias)
                self.assertEqual(destination.read_text(), "previous")

    def test_incomplete_saved_identity_blocks_export_and_rolls_back_reimport(self):
        now = 1700001000
        keys = [(SENSOR, QUANTITY)]
        history = snapshot()
        board, boot = "grova-core-001122334455", "01" * 8
        history["capture"] = {"cube_id": board, "boot_session_id": boot}
        history["samples"][1]["epoch_s"] = now
        history["series"][0]["values"][1] = None
        with tempfile.TemporaryDirectory() as directory:
            archive, src = Path(directory) / "board.sqlite", Path(directory) / "live.json"
            configure(archive, "board", 1, now)
            src.write_text(json.dumps(history))
            ingest(archive, src, "board", keys, now)
            history["samples"][0]["epoch_s"] = now - 30
            src.write_text(json.dumps(history))
            for cube, session in ((None, boot), (board, None), ("bad", boot), (board, "")):
                with closing(sqlite3.connect(archive)) as db, db:
                    db.execute("UPDATE points SET cube_id=?,boot_session_id=?", (cube, session))
                for fmt in ("jsonl", "influx", "csv"):
                    for alias in (None, "Shelf"):
                        stream = io.StringIO()
                        with self.subTest(cube=cube, session=session, fmt=fmt, alias=alias):
                            with self.assertRaisesRegex(ValueError, "identity"):
                                export_window(archive, keys, None, None, now, stream, output_format=fmt,
                                              controller_alias=alias)
                            self.assertEqual(stream.getvalue(), "")
                with self.assertRaisesRegex(ValueError, "identity"):
                    ingest(archive, src, "board", keys, now)
                with closing(sqlite3.connect(archive)) as db:
                    self.assertEqual(db.execute("SELECT epoch,cube_id,boot_session_id FROM points").fetchall(),
                                     [(now, cube, session)])

    def test_export_budget_counts_utf8_before_publish_for_files_and_pipes(self):
        now = 1700001000
        keys = [(SENSOR, QUANTITY)]
        history = snapshot()
        for i in range(2):
            history["samples"][i]["epoch_s"] = now - 1 + i
        with tempfile.TemporaryDirectory() as directory:
            archive, src = Path(directory) / "board.sqlite", Path(directory) / "live.json"
            target = Path(directory) / "retained"
            label = "Gew\u00e4chshaus"
            configure(archive, label, 1, now)
            src.write_text(json.dumps(history))
            ingest(archive, src, label, keys, now)
            for fmt in ("jsonl", "influx", "csv"):
                def export(dest, limit=None, start=None):
                    export_window(archive, keys, start, None, now, dest, output_format=fmt, max_bytes=limit)
                reference = io.StringIO()
                export(reference)
                data = reference.getvalue().encode("utf-8")
                self.assertEqual(data.count(b"\n"), 3 if fmt == "csv" else 2)
                if fmt in ("influx", "csv"):
                    self.assertGreater(len(data), len(reference.getvalue()))
                for limit in (0, len(data)-1, -1, True, 1.5):
                    output = io.StringIO()
                    target.write_bytes(b"prior")
                    for dest in (target, output):
                        with self.subTest(fmt=fmt, limit=limit, dest=dest), self.assertRaisesRegex(ValueError, "byte limit"):
                            export(dest, limit)
                    self.assertEqual(target.read_bytes(), b"prior")
                    self.assertEqual(output.getvalue(), "")
                    self.assertFalse(list(target.parent.glob(".grova-export-*")))
                export(target, len(data))
                self.assertEqual(target.read_bytes(), data)
                export(target, 0, now+1)
                self.assertEqual(target.read_bytes(), b"")

    def test_export_rejects_invalid_stored_values_and_uptimes_even_on_gaps(self):
        now = 1700001000
        keys = [(SENSOR, QUANTITY)]
        history = snapshot()
        for i in range(2):
            history["samples"][i]["epoch_s"] = now - 1 + i
        with tempfile.TemporaryDirectory() as directory:
            archive, src = Path(directory) / "board.sqlite", Path(directory) / "live.json"
            configure(archive, "board", 1, now)
            src.write_text(json.dumps(history))
            ingest(archive, src, "board", keys, now)
            for uptime, value in ((30000, "missing"), (30000, 1e100), (-1, 21), (2**32, None)):
                with closing(sqlite3.connect(archive)) as db, db:
                    db.execute("UPDATE points SET uptime=?,value=? WHERE epoch=?", (uptime, value, now))
                for fmt in ("jsonl", "influx", "csv"):
                    stream = io.StringIO()
                    with self.subTest(uptime=uptime, value=value, fmt=fmt), self.assertRaisesRegex(ValueError, "stored"):
                        export_window(archive, keys, None, None, now, stream, output_format=fmt)
                    self.assertEqual(stream.getvalue(), "")

    def test_integer_measurements_must_round_trip_through_sqlite_real(self):
        now = 1700001000
        with tempfile.TemporaryDirectory() as directory:
            archive, src = Path(directory) / "history.sqlite", Path(directory) / "live.json"
            configure(archive, "fixture", 1, now)
            history = snapshot()

            def store(at):
                src.write_text(json.dumps(history))
                return ingest(archive, src, "fixture", [(SENSOR, QUANTITY)], at)

            history["samples"][0]["epoch_s"] = now - 86400
            self.assertEqual(store(now)["inserted"], 1)
            history["samples"][1]["epoch_s"] = now
            history["samples"][2]["epoch_s"] = now + 1
            values = history["series"][0]["values"]
            for invalid in (2**53 + 1, -(2**53 + 1), 2**63 + 1):
                values[2] = invalid
                with self.subTest(value=invalid), self.assertRaisesRegex(ValueError, "exactly"):
                    store(now + 1)
            with closing(sqlite3.connect(archive)) as db:
                self.assertEqual(db.execute("SELECT epoch FROM points").fetchall(), [(now - 86400,)])

            values[1:3] = [2**53, 2**63]
            result = store(now + 1)
            self.assertEqual((result["inserted"], result["expired_points"]), (2, 1))
            self.assertEqual(store(now + 1)["existing"], 2)
            with closing(sqlite3.connect(archive)) as db:
                self.assertEqual(db.execute("SELECT value FROM points ORDER BY epoch").fetchall(), [(2**53,), (2**63,)])

    def test_reimport_without_ages_rejects_corrupt_stored_age_atomically(self):
        now = 1700001000
        keys = [(SENSOR, QUANTITY)]
        history = snapshot()
        history["samples"][1]["epoch_s"] = now
        with tempfile.TemporaryDirectory() as directory:
            archive, src = Path(directory) / "board.sqlite", Path(directory) / "live.json"
            configure(archive, "board", 1, now, max_kib=128)
            src.write_text(json.dumps(history))
            ingest(archive, src, "board", keys, now)
            history["samples"][0]["epoch_s"] = now - 30
            src.write_text(json.dumps(history))
            for age in (-1, 10000, 1.5, "bad"):
                with closing(sqlite3.connect(archive)) as db, db:
                    db.execute("PRAGMA ignore_check_constraints=ON")
                    db.execute("UPDATE points SET sample_age_ms=? WHERE epoch=?", (age, now))
                with self.subTest(age=age), self.assertRaisesRegex(ValueError, "stored"):
                    ingest(archive, src, "board", keys, now)
                with closing(sqlite3.connect(archive)) as db:
                    self.assertEqual(db.execute("SELECT epoch,sample_age_ms FROM points").fetchall(), [(now, age)])
            with closing(sqlite3.connect(archive)) as db, db:
                db.execute("UPDATE points SET sample_age_ms=9999")
            result = ingest(archive, src, "board", keys, now)
            self.assertEqual((result["existing"], result["inserted"]), (1, 1))

    def test_archive_interrupted_import_rolls_back_after_reopen(self):
        now = 1700001000
        history = snapshot()
        for i, sample in enumerate(history["samples"]):
            sample["epoch_s"] = now - 300 + i * 30
        with tempfile.TemporaryDirectory() as directory:
            directory = Path(directory)
            src, archive = directory / "sample.json", directory / "archive.sqlite"
            src.write_text(json.dumps(history), encoding="utf-8")
            configure(archive, "board", 2, now)
            # Terminate inside SQLite's third INSERT before the transaction commits.
            child = """
import os, sys
from pathlib import Path
sys.path.insert(0, sys.argv[1])
import archive_history as archive
original = archive.open_existing
def interrupted(path):
    db = original(path)
    inserts = 0
    def trace(statement):
        nonlocal inserts
        if statement.startswith("INSERT INTO points"):
            inserts += 1
            if inserts == 3: os._exit(17)
    db.set_trace_callback(trace)
    return db
archive.open_existing = interrupted
archive.ingest(Path(sys.argv[2]), Path(sys.argv[3]), "board", [(sys.argv[4], sys.argv[5])], int(sys.argv[6]))
"""
            result = subprocess.run([sys.executable, "-c", child, str(ROOT / "tools"), str(archive),
                                     str(src), SENSOR, QUANTITY, str(now)], capture_output=True)
            self.assertEqual(result.returncode, 17, result.stderr)
            self.assertEqual(ingest(archive, src, "board", [(SENSOR, QUANTITY)], now)["inserted"], 11)
            with closing(sqlite3.connect(archive)) as db:
                self.assertEqual(db.execute("PRAGMA integrity_check").fetchone(), ("ok",))

    def test_interrupted_retention_change_preserves_schema_settings_and_points(self):
        now = 1700001000
        key = (SENSOR, QUANTITY)
        with tempfile.TemporaryDirectory() as directory:
            archive = Path(directory) / "history.sqlite"
            src = Path(directory) / "samples.json"
            configure(archive, "board", 2, now)
            history = snapshot()
            for i, sample in enumerate(history["samples"]):
                sample["epoch_s"] = now - 86401 + i * 30
            src.write_text(json.dumps(history), encoding="utf-8")
            self.assertEqual(ingest(archive, src, "board", [key], now)["inserted"], 11)
            # Exit after expiry and schema migration have executed, before commit.
            child = """
import os, sys
from pathlib import Path
sys.path.insert(0, sys.argv[1])
import archive_history as archive
expire = archive.expire
def interrupt(db, days, now):
    removed = expire(db, days, now)
    settings = db.execute("SELECT days,max_kib FROM settings").fetchone()
    if (removed, settings, db.in_transaction, archive.archive_version(db)) != (1, (1, 256), True, 4):
        raise RuntimeError("Unexpected state before process termination")
    os._exit(17)
archive.expire = interrupt
archive.configure(Path(sys.argv[2]), "board", 1, int(sys.argv[3]), max_kib=256)
"""
            result = subprocess.run([sys.executable, "-c", child, str(ROOT / "tools"), str(archive), str(now)],
                                    capture_output=True, timeout=15)
            self.assertEqual(result.returncode, 17, result.stderr)
            with closing(sqlite3.connect(archive)) as db:
                self.assertEqual(db.execute("PRAGMA integrity_check").fetchone(), ("ok",))
                self.assertEqual(db.execute("PRAGMA user_version").fetchone(), (3,))
                self.assertEqual(db.execute("SELECT * FROM settings").fetchone(), (1, "board", 2))
            self.assertEqual(ingest(archive, src, "board", [key], now)["existing"], 11)
            self.assertEqual(configure(archive, "board", 1, now, max_kib=256),
                             {"controller": "board", "retention_days": 1, "expired_points": 1, "max_kib": 256})
            retry = ingest(archive, src, "board", [key], now)
            self.assertEqual((retry["outside_retention"], retry["existing"], retry["inserted"]), (1, 10, 0))

    def test_slow_export_releases_read_lock_before_delivery(self):
        now = 1700001000
        with tempfile.TemporaryDirectory() as directory:
            archive = Path(directory) / "history.sqlite"
            configure(archive, "board", 2, now)
            rows = [(now - 1000 + i, SENSOR, QUANTITY, "C", "sensor", i, 18, None, None, None)
                    for i in range(1000)]
            with closing(sqlite3.connect(archive)) as db, db:
                db.executemany("INSERT INTO points VALUES(?,?,?,?,?,?,?,?,?,?)", rows)

            class Consumer(io.StringIO):
                def write(self, text):
                    if not self.tell():
                        # A second process could prune as soon as the first bytes reach the pipe.
                        with closing(sqlite3.connect(archive, timeout=0)) as writer, writer:
                            writer.execute("DELETE FROM points")
                    return super().write(text)

            output = Consumer()
            export_window(archive, [(SENSOR, QUANTITY)], None, None, now, output)
            self.assertGreater(len(output.getvalue()), 64 * 1024)
            self.assertEqual([json.loads(line)["epoch_s"] for line in output.getvalue().splitlines()],
                             [row[0] for row in rows])
            with closing(sqlite3.connect(archive)) as reader:
                self.assertEqual(reader.execute("SELECT count(*) FROM points").fetchone(), (0,))

    def test_invalid_saved_retention_preserves_existing_samples(self):
        now = 1700001000
        history = snapshot()
        history["samples"][0]["epoch_s"] = now - 10
        keys = [(SENSOR, QUANTITY)]
        with tempfile.TemporaryDirectory() as directory:
            archive, src = Path(directory) / "archive.sqlite", Path(directory) / "snapshot.json"
            src.write_text(json.dumps(history), encoding="utf-8")
            configure(archive, "board", 1, now)
            self.assertEqual(ingest(archive, src, "board", keys, now)["inserted"], 1)
            with closing(sqlite3.connect(archive)) as db:
                for invalid in (0, -1, 367, 0.5, "invalid"):
                    with self.subTest(days=invalid):
                        with db:
                            db.execute("UPDATE settings SET days=?", (invalid,))
                        before = db.execute("SELECT * FROM points").fetchall()
                        with self.assertRaisesRegex(ValueError, "Retention"):
                            prune(archive, now)
                        with self.assertRaisesRegex(ValueError, "Retention"):
                            ingest(archive, src, "board", keys, now)
                        output = io.StringIO()
                        with self.assertRaisesRegex(ValueError, "Retention"):
                            export_window(archive, keys, None, None, now, output)
                        self.assertEqual(output.getvalue(), "")
                        self.assertEqual(db.execute("SELECT * FROM points").fetchall(), before)
                self.assertEqual(configure(archive, "board", 2, now)["expired_points"], 0)
                self.assertEqual(ingest(archive, src, "board", keys, now)["existing"], 1)

    def test_invalid_size_ceiling_blocks_writes_and_backup_but_allows_read_only_recovery(self):
        now = 1700001000
        history = snapshot()
        history["samples"][0]["epoch_s"] = now - 10
        keys = [(SENSOR, QUANTITY)]
        with tempfile.TemporaryDirectory() as directory:
            archive, src, target = (Path(directory) / name for name in ("history.sqlite", "src.json", "copy.sqlite"))
            src.write_text(json.dumps(history), encoding="utf-8")
            configure(archive, "board", 2, now, max_kib=1024)
            self.assertEqual(ingest(archive, src, "board", keys, now)["inserted"], 1)
            expected = io.StringIO()
            export_window(archive, keys, None, None, now, expected)
            self.assertEqual(len(expected.getvalue().splitlines()), 1)
            later = now + 3 * 86400
            with closing(sqlite3.connect(archive)) as db:
                original = db.execute("SELECT * FROM points").fetchall()
                for ceiling in (-1, 0.5, "invalid", 1):
                    with self.subTest(ceiling=ceiling):
                        with db:
                            db.execute("UPDATE settings SET max_kib=?", (ceiling,))
                        for action, args in [(prune, (archive, later)), (configure, (archive, "board", 1, later)),
                                             (ingest, (archive, src, "board", keys, later)),
                                             (backup_archive, (archive, target, later))]:
                            with self.subTest(action=action.__name__), self.assertRaisesRegex(ValueError, "size"):
                                action(*args)
                        self.assertFalse(target.exists())
                        self.assertEqual(db.execute("SELECT days,max_kib FROM settings").fetchone(), (2, ceiling))
                        self.assertEqual(db.execute("SELECT * FROM points").fetchall(), original)
                        recovered = io.StringIO()
                        export_window(archive, keys, None, None, now, recovered)
                        self.assertEqual(recovered.getvalue(), expected.getvalue())
            configure(archive, "board", 2, now, max_kib=1024)
            self.assertEqual(backup_archive(archive, target, now)["points"], 1)
            self.assertEqual(prune(archive, later)["expired_points"], 1)

    def test_saved_database_size_limit_and_atomic_retry(self):
        now = 1700001000
        history = snapshot()
        for i, sample in enumerate(history["samples"]):
            sample["epoch_s"] = now - 300 + i * 30
        selection = [(row["source"], row["signal"]) for row in history["series"]]
        with tempfile.TemporaryDirectory() as directory:
            src, archive = Path(directory) / "sample.json", Path(directory) / "archive.sqlite"
            src.write_text(json.dumps(history), encoding="utf-8")
            configure(archive, "board", 2, now)
            ceiling = archive.stat().st_size // 1024
            with self.assertRaisesRegex(ValueError, "exceeds"):
                configure(archive, "board", 1, now, max_kib=ceiling - 1)
            self.assertEqual(prune(archive, now)["retention_days"], 2)
            self.assertEqual(configure(archive, "board", 1, now, max_kib=ceiling)["max_kib"], ceiling)
            self.assertEqual(configure(archive, "board", 2, now)["max_kib"], ceiling)
            for _ in range(2):
                with self.assertRaises(sqlite3.OperationalError) as error:
                    ingest(archive, src, "board", selection, now)
                self.assertEqual(error.exception.sqlite_errorcode, sqlite3.SQLITE_FULL)
                self.assertLessEqual(archive.stat().st_size, ceiling * 1024)
                with closing(sqlite3.connect(archive)) as db:
                    self.assertEqual(db.execute("SELECT count(*) FROM points").fetchone(), (0,))
            configure(archive, "board", 2, now, max_kib=0)
            result = ingest(archive, src, "board", selection, now)
            self.assertGreater(result["inserted"], 0)
            self.assertEqual(ingest(archive, src, "board", selection, now)["existing"], result["inserted"])
            configure(archive, "board", 2, now, max_kib=archive.stat().st_size // 1024 + 8)
            self.assertEqual(ingest(archive, src, "board", selection, now)["existing"], result["inserted"])

    def test_full_measured_age_selection_rolls_back_expiry_and_retries(self):
        now = 1701000000
        cube, boot = "grova-core-001122334455", "ab" * 8
        keys = [(f"sensor{i}", QUANTITY) for i in range(64)]
        samples = [{"uptime_ms": i * 30000, "epoch_s": now - (119-i) * 30} for i in range(120)]

        def respond(origin, route, limit, *, history_series):
            self.assertEqual(limit, 24 * 1024)
            source, signal = history_series
            index = int(source.removeprefix("sensor"))
            values = [None if i % 10 == 0 else index for i in range(120)]
            return {"volatile": True, "interval_s": 30, "capture": {"cube_id": cube, "boot_session_id": boot},
                    "samples": samples, "series": [{"source": source, "signal": signal, "kind": "sensor", "unit": "C",
                    "values": values, "sample_age_ms": [None if v is None else index + 1 for v in values]}]}

        with tempfile.TemporaryDirectory() as directory, patch("archive_history.time.time", return_value=now):
            archive = Path(directory) / "full.sqlite"
            configure(archive, cube, 1, now, max_kib=64)
            with closing(sqlite3.connect(archive)) as db, db:
                db.execute("INSERT INTO points VALUES(?,?,?,?,?,?,?,?,?,?)",
                           (now-86401, "prior", QUANTITY, "C", "sensor", 10, 1, 1, cube, boot))
            def record():
                with patch("archive_history.request_json", side_effect=respond) as get:
                    try:
                        return pull(archive, "fixture", cube, keys, boot, sample_ages=True)
                    finally:
                        self.assertEqual(get.call_count, 64)
            with self.assertRaises(sqlite3.OperationalError) as full:
                record()
            self.assertEqual(full.exception.sqlite_errorcode, sqlite3.SQLITE_FULL)
            with closing(sqlite3.connect(archive)) as db:
                self.assertEqual(db.execute("SELECT source FROM points").fetchall(), [("prior",)])
            # Advance the size limit before the old point reaches expiry on the retry.
            configure(archive, cube, 1, now - 2, max_kib=2048)
            result = record()
            self.assertEqual((result["inserted"], result["expired_points"]), (7680, 1))
            self.assertEqual(record()["existing"], 7680)
            with closing(sqlite3.connect(archive)) as db:
                self.assertEqual(db.execute("SELECT count(*) FROM points WHERE value IS NULL "
                                            "AND sample_age_ms IS NULL").fetchone(), (768,))
                self.assertEqual(db.execute("SELECT value,sample_age_ms FROM points WHERE source='sensor63' "
                                            "AND uptime=30000").fetchone(), (63, 64))

    def test_archive_full_rolls_back_whole_import(self):
        now = 1700001000
        history = snapshot()
        for i, sample in enumerate(history["samples"]):
            sample["epoch_s"] = now - 300 + i * 30
        with tempfile.TemporaryDirectory() as directory:
            directory = Path(directory)
            src, archive = directory / "sample.json", directory / "archive.sqlite"
            configure(archive, "board", 2, now)
            src.write_text(json.dumps(history), encoding="utf-8")
            def capped(path):
                db = sqlite3.connect(path)
                pages = db.execute("PRAGMA page_count").fetchone()[0]
                db.execute(f"PRAGMA max_page_count={pages}")
                return db
            selection = [(row["source"], row["signal"]) for row in history["series"]]
            with patch("archive_history.open_existing", capped), self.assertRaisesRegex(sqlite3.OperationalError, "full"):
                ingest(archive, src, "board", selection, now)
            self.assertEqual(ingest(archive, src, "board", selection, now)["existing"], 0)

    def test_pinned_history_fails_before_output_or_archive_mutation(self):
        now, board, boot = 1700000000, "grova-core-001122AABBCC", "0123456789abcdef"
        history = snapshot()
        history["samples"][0]["epoch_s"] = now
        with tempfile.TemporaryDirectory() as directory:
            directory = Path(directory)
            src, archive, output = directory / "history.json", directory / "archive.sqlite", directory / "points.lp"
            configure(archive, "alias", 30, now)
            output.write_bytes(b"previous export")
            keys = [(SENSOR, QUANTITY)]
            for metadata in (None, {"cube_id": board, "boot_session_id": "f" * 16},
                             {"cube_id": "grova-core-001122AABBCD", "boot_session_id": boot}):
                if metadata is not None:
                    history["capture"] = metadata
                src.write_text(json.dumps(history), encoding="utf-8")
                with self.assertRaises(ValueError):
                    ingest(archive, src, "alias", keys, now, cube_id=board, boot=boot)
                with self.assertRaises(ValueError):
                    export_history(src, output, "alias", keys, cube_id=board, boot=boot)
                self.assertEqual(output.read_bytes(), b"previous export")
            history["capture"] = {"cube_id": board, "boot_session_id": boot}
            src.write_text(json.dumps(history), encoding="utf-8")
            self.assertEqual(ingest(archive, src, "alias", keys, now, cube_id=board, boot=boot)["inserted"], 1)
            export_history(src, output, "alias", keys, cube_id=board, boot=boot)
            self.assertNotIn(board, output.read_text())

    def test_archive_keeps_foreign_database_intact(self):
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "foreign.sqlite"
            with closing(sqlite3.connect(path)) as db:
                db.execute("CREATE TABLE unrelated(value)")
            initial = path.read_bytes()
            with self.assertRaisesRegex(ValueError, "GROVA history archive"):
                configure(path, "board", 30, 1700000000)
            self.assertEqual(path.read_bytes(), initial)

    def compare(self, history):
        return compare_history(history, OUTPUT, SENSOR, QUANTITY, window_minutes=2)

    def test_reports_an_observed_difference_across_uptime_wrap(self):
        report = self.compare(snapshot(UINT32_MAX - 140_000))
        self.assertEqual(report["status"], "observed")
        self.assertGreater(report["transition"]["previous_uptime_ms"], report["transition"]["changed_uptime_ms"])
        self.assertEqual((report["before_median"], report["after_median"], report["observed_difference"]),
                         (20, 23.5, 3.5))
        self.assertEqual((report["before_samples"], report["after_samples"], report["required_samples_per_window"]),
                         (4, 4, 3))

    def test_excludes_measurements_predating_either_window_across_wrap(self):
        history = snapshot(UINT32_MAX - 140_000)
        self.assertEqual(self.compare(history)["sensor_timing"], "capture_only")
        sensor = history["series"][0]
        sensor["sample_age_ms"] = [1] * 11
        report = self.compare(history)
        self.assertEqual(report["sensor_timing"], "measurement_age")
        self.assertEqual((report["before_samples"], report["after_samples"]), (3, 3))
        self.assertEqual((report["before_median"], report["after_median"]), (20, 24))
        sensor["sample_age_ms"][7] = None
        report = self.compare(history)
        self.assertEqual(report["status"], "insufficient_sensor_samples")
        self.assertNotIn("observed_difference", report)
        sensor["sample_age_ms"][5] = 0
        self.assertEqual(self.compare(history)["status"], "observed")

    def test_pairs_shifted_identified_exports_using_only_shared_readings(self):
        history = snapshot(UINT32_MAX - 140_000)
        history["capture"] = {"cube_id": "grova-core-001122334455", "boot_session_id": "01" * 8}
        selected = snapshot(UINT32_MAX - 140_000)
        selected["capture"] = dict(history["capture"])
        selected["series"] = [selected["series"][0]]
        row = selected["series"][0]
        del selected["samples"][:2]
        del row["values"][:2]
        row["sample_age_ms"] = [1] * 9

        def compare():
            return compare_history(history, OUTPUT, SENSOR, QUANTITY, 2, sensor_history=selected)

        report = compare()
        self.assertEqual((report["before_samples"], report["after_samples"], report["observed_difference"]), (3, 3, 4))
        for field, other in (("cube_id", "grova-core-001122334456"), ("boot_session_id", "02" * 8)):
            with patch.dict(selected["capture"], {field: other}), self.assertRaisesRegex(ValueError, "identity"):
                compare()
        row["values"][0] += 1
        with self.assertRaisesRegex(ValueError, "shared reading"):
            compare()
        row["values"][0] -= 1
        del selected["samples"][2], row["values"][2], row["sample_age_ms"][2]
        with self.assertRaisesRegex(ValueError, "sequence"):
            compare()

    def test_withholds_the_difference_when_another_output_changes(self):
        history = snapshot()
        fan = next(row for row in history["series"] if row["source"] == "FAN1")
        fan["values"][6:] = [30] * 5
        report = self.compare(history)
        self.assertEqual(report["status"], "concurrent_output_changes")
        self.assertEqual(report["concurrent_outputs"], ["FAN1"])
        self.assertNotIn("observed_difference", report)

    def test_withholds_the_difference_when_the_selected_output_also_changes_within_a_window(self):
        history = snapshot()
        selected = next(row for row in history["series"] if row["source"] == OUTPUT)
        selected["values"][2] = 1
        self.assertEqual(self.compare(history)["status"], "additional_selected_output_changes")

    def test_requires_percent_units_on_selected_and_competing_ports(self):
        history = snapshot()
        selected = next(row for row in history["series"] if row["source"] == OUTPUT)
        selected["unit"] = "V"
        with self.assertRaisesRegex(ValueError, "percentage series"):
            self.compare(history)
        selected["unit"] = "%"
        next(row for row in history["series"] if row["source"] == "FAN1")["unit"] = "W"
        report = self.compare(history)
        self.assertEqual(report["outputs_without_complete_evidence"], ["FAN1"])
        self.assertNotIn("observed_difference", report)

    def test_too_close_captures_cannot_satisfy_window_coverage(self):
        history = snapshot(UINT32_MAX - 140_000)
        history["samples"][7]["uptime_ms"] -= 1
        report = self.compare(history)
        self.assertEqual(report["status"], "captures_too_close")
        self.assertNotIn("observed_difference", report)
        history["samples"][7]["uptime_ms"] += 1
        self.assertEqual(self.compare(history)["status"], "observed")

    def test_requires_known_outputs_and_enough_valid_sensor_samples(self):
        history = snapshot()
        history["series"] = [row for row in history["series"] if row["source"] != "FAN2"]
        report = self.compare(history)
        self.assertEqual(report["status"], "output_coverage")
        self.assertEqual(report["outputs_without_complete_evidence"], ["FAN2"])
        history = snapshot()
        history["series"][0]["values"][6] = history["series"][0]["values"][7] = None
        self.assertEqual(self.compare(history)["status"], "insufficient_sensor_samples")

    def test_rejects_invalid_or_incomplete_snapshot_windows(self):
        history = snapshot()
        history["samples"][4]["uptime_ms"] = 0
        with self.assertRaisesRegex(ValueError, "out of order"):
            self.compare(history)
        history = snapshot()
        for sample in history["samples"]:
            if sample["uptime_ms"] >= 180_000:
                sample["uptime_ms"] += 120_000
        self.assertEqual(self.compare(history)["status"], "capture_gap")
        history = snapshot()
        del history["samples"][9:]
        for row in history["series"]:
            del row["values"][9:]
        self.assertEqual(self.compare(history)["status"], "window_not_retained")

    def test_cli_reports_a_paused_capture_without_an_observed_transition(self):
        history = snapshot()
        for row in history["series"]:
            if row["kind"] == "output":
                row["values"] = [0] * len(history["samples"])
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "history.json"
            path.write_text(json.dumps(history), encoding="utf-8")
            result = subprocess.run(
                [sys.executable, str(ROOT / "tools/compare_actuation_history.py"), str(path),
                 "--output", OUTPUT, "--sensor-source", SENSOR, "--quantity", QUANTITY],
                capture_output=True, text=True,
            )
        self.assertEqual(result.returncode, 1, result.stderr)
        self.assertEqual(json.loads(result.stdout)["status"], "no_observed_transition")


if __name__ == "__main__":
    unittest.main()
