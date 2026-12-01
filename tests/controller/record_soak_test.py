import io
import json
import sys
import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "tools"))
import record_soak


class RecordSoakTest(unittest.TestCase):
    def test_records_and_summarizes_psram_with_missing_and_zero_values(self):
        baseline = {
            "cube_id": "test-controller", "firmware_version": "test-build",
            "rest_mode": {"enabled": True}, "outputs": [{"percent": 0}] * 5,
            "healthy": True, "warning": "OK", "devices": [],
        }
        initial = {"free_psram": 6000, "minimum_free_psram": 5000, "largest_free_psram_block": 4000}
        final = {"free_psram": 0, "minimum_free_psram": 0, "largest_free_psram_block": 0}
        statuses = [
            {**baseline, "uptime_s": 100, **initial},
            {**baseline, "uptime_s": 101},
            {**baseline, "uptime_s": 102, **final},
        ]
        elapsed = 0

        def advance(delay):
            nonlocal elapsed
            elapsed += delay

        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "soak.jsonl"
            argv = ["record_soak.py", "http://grova.test", "--version", "test-build",
                    "--output", str(path), "--duration", "2", "--interval", "1"]
            responses = [io.StringIO(json.dumps(status)) for status in statuses]
            with (patch.object(sys, "argv", argv),
                  patch.object(record_soak, "urlopen", side_effect=responses) as get_status,
                  patch.object(record_soak.time, "monotonic", side_effect=lambda: elapsed),
                  patch.object(record_soak.time, "sleep", side_effect=advance)):
                self.assertEqual(record_soak.main(), 0)
            self.assertEqual(get_status.call_count, 3)
            rows = [json.loads(line) for line in path.read_text(encoding="utf-8").splitlines()]
            samples = [row for row in rows if row["type"] == "sample"]
            for key in initial:
                self.assertEqual([sample[key] for sample in samples], [initial[key], None, final[key]])
            summary = record_soak.summarize(path)

        self.assertTrue(summary["status_checks_passed"])
        self.assertEqual(summary["free_psram_first_bytes"], 6000)
        self.assertEqual(summary["free_psram_last_bytes"], 0)
        self.assertEqual(summary["free_psram_min_bytes"], 0)
        self.assertEqual(summary["psram_low_water_min_bytes"], 0)
        self.assertEqual(summary["largest_free_psram_block_min_bytes"], 0)

    def test_summarizes_existing_logs_without_psram_fields(self):
        rows = [
            {"type": "start", "firmware": "prior-build", "duration_s": 1, "interval_s": 1},
            {"type": "sample", "healthy": True, "elapsed_s": 0, "free_heap": 12345},
            {"type": "finished", "elapsed_s": 1},
        ]
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "prior-soak.jsonl"
            path.write_text("".join(json.dumps(row) + "\n" for row in rows), encoding="utf-8")
            summary = record_soak.summarize(path)

        self.assertTrue(summary["status_checks_passed"])
        self.assertEqual(summary["free_heap_min_bytes"], 12345)
        for key in ("free_psram_first_bytes", "free_psram_last_bytes", "free_psram_min_bytes",
                    "psram_low_water_min_bytes", "largest_free_psram_block_min_bytes"):
            self.assertIsNone(summary[key])


if __name__ == "__main__":
    unittest.main()
