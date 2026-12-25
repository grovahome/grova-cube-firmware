"""Verify local preparation does not invent observations or copy unrelated build files."""

from copy import deepcopy
import hashlib
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest
from unittest.mock import patch

from check_ota_test import BOARD, ota_image
import check_founder_bench as bench
import prepare_founder_bench as prepare


DEV = b"\x1eGROVA-FOUNDER-S3:founder-dev.20261224.567\0GROVA-PLAN:3\0"


class PrepareTest(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.folder = Path(temp.name)
        self.archive = self.folder / "archive"
        self.plan = self.archive / "plan.json"
        self.application = self.folder / "firmware.bin"
        self.application.write_bytes(ota_image(identity=DEV))
        (self.folder / "unrelated.pem").write_text("never copy this adjacent file")

    def command(self, action, *options, code=0):
        result = subprocess.run([sys.executable, prepare.__file__, action, self.archive,
                                 "--board-id", BOARD, "--chip-revision", "1", *options],
                                capture_output=True, text=True)
        self.assertEqual(result.returncode, code, result.stderr)
        if code:
            self.assertFalse(result.stdout)
            self.assertNotIn("Traceback", result.stderr)
            return result.stderr
        return json.loads(result.stdout)

    def draft(self):
        return self.command("init", "--application", self.application)

    def completed(self):
        self.draft()
        plan = json.loads(self.plan.read_text())
        plan["fixture"] = "synthetic board"
        plan["power"]["limits_v"] = dict(H2_1=["4", "6"], H2_2=["4", "6"], H2_3=["-1", "1"],
                                           U10_VIN=["4", "6"], U10_EN=["1", "6"], **{"3V3": ["3", "4"]})
        plan["manual"]["limits_v"] = dict(GPIO0=["-0.1", "0.5"], GPIO46=["-0.1", "0.5"])
        plan["rtc"].update(min_duration_ms=3600000, max_error_ms=2000)
        for name in ("reset", "ota"):
            plan[name].update(max_gap_ms="2", time_uncertainty_ms="0.5", min_pulse_ms="3")
            for channel in plan[name]["channels"]:
                plan[name]["channels"][channel] = ["1", "0", "0.1"]
        plan["ota"]["slot"] = "ota_1"
        for name in ("sensor", "bus"):
            plan[name].update(source="SHT4x@ch3/0x44", signal="climate.temperature_c",
                              max_loss_to_sample_ms=4000, max_reconnect_to_sample_ms=2000)
        for name in ("FAN1", "FAN2"):
            plan[name].update(levels_pct=["1", "5", "0.1"], max_gap_ms="2", time_uncertainty_ms="0.5",
                              min_off_ms="500", max_cutoff_ms="3000")
        self.plan.write_text(json.dumps(plan))
        return plan

    def test_only_selected_verified_image_and_blank_worksheets(self):
        report = self.draft()
        self.assertEqual(report["status"], "DRAFT")
        self.assertEqual(report["physical_acceptance"], "OPEN")
        self.assertEqual({p.name for p in self.archive.iterdir()}, {"firmware.bin", "plan.json", "worksheets"})
        copied = (self.archive / "firmware.bin").read_bytes()
        self.assertEqual(copied, self.application.read_bytes())
        plan = json.loads(self.plan.read_text())
        self.assertEqual(plan["application_sha256"], hashlib.sha256(copied).hexdigest())
        self.assertIsNone(plan["fixture"])
        sheets = self.archive / "worksheets"
        self.assertEqual({p.stem for p in sheets.glob("*.json")}, set(bench.STAGES))
        self.assertTrue((sheets / "README.md").is_file())
        for name in bench.STAGES:
            self.assertIn(name, plan)
            sheet = json.loads((sheets / (name + ".json")).read_text())
            self.assertEqual(sheet.pop("cube_id"), BOARD)
            if name in ("FAN1", "FAN2"):
                self.assertEqual(sheet.pop("fan"), name)
            def blank(value):
                if isinstance(value, dict):
                    return all(map(blank, value.values()))
                if isinstance(value, list):
                    return all(map(blank, value))
                return value is None
            self.assertTrue(blank(sheet) and blank(plan[name]), name)
        self.assertIn("fixture", self.command("preflight", code=2))

    def test_verified_identity_and_completed_plan_leave_all_evidence_missing(self):
        self.completed()
        original = self.plan.read_bytes()
        report = self.command("preflight")
        self.assertEqual(report["status"], "PLAN_VALID")
        self.assertEqual(report["physical_acceptance"], "OPEN")
        self.assertEqual(report["checked_stages"], list(bench.STAGES))
        self.assertEqual(self.plan.read_bytes(), original)
        result = bench.check(self.archive, BOARD)
        self.assertEqual(result["evidence_verdict"], "INCOMPLETE")
        self.assertTrue(all(entry["verdict"] == "MISSING" for entry in result["stages"].values()))
        self.assertEqual(report["plan_sha256"], result["plan_sha256"])

    def test_checklist_of_untouched_draft_never_counts_blank_sheets_as_evidence(self):
        self.draft()
        report = bench.checklist(self.archive, BOARD)
        self.assertEqual(report["checklist_status"], "INCOMPLETE")
        self.assertEqual(set(report["plan_errors"]), {"fixture", *bench.STAGES})
        self.assertIn("fixture", report["missing_plan_fields"])
        self.assertIn("reset.channels.OUT5_1", report["missing_plan_fields"])
        self.assertIn("ota.slot", report["missing_plan_fields"])
        for stage in bench.STAGES:
            self.assertIn(stage + "/record.json", report["missing_files"])
        self.assertFalse(report["invalid_paths"])
        self.assertNotIn("evidence_verdict", report)
        with self.assertRaisesRegex(ValueError, "fixture"):
            bench.check(self.archive, BOARD)
        with self.assertRaisesRegex(ValueError, "board"):
            bench.checklist(self.archive, "grova-core-112233445566")
        (self.archive / "firmware.bin").write_bytes(b"wrong")
        with self.assertRaises(ValueError):
            bench.checklist(self.archive, BOARD)

    def test_partial_preflight_and_real_record_format(self):
        plan = self.completed()
        plan["rtc"]["min_duration_ms"] = None
        self.plan.write_text(json.dumps(plan))
        self.assertIn("rtc", self.command("preflight", code=2))
        partial = self.command("preflight", "--stage", "power", "--stage", "manual")
        self.assertEqual(partial["checked_stages"], ["power", "manual"])
        sheet = json.loads((self.archive / "worksheets" / "power.json").read_text())
        sheet.update(plan_sha256=partial["plan_sha256"], date="2026-12-24", instrument="fixture", h2="1-2",
                     external_power_connected=False, u10_enable_circuit="fixture")
        for pin in sheet["measured_v"]:
            sheet["measured_v"][pin] = [{"3V3": "3.3", "H2_3": "0"}.get(pin, "5"), "0.01"]
        folder = self.archive / "power"
        folder.mkdir()
        (folder / "record.json").write_text(json.dumps(sheet))
        self.assertEqual(bench.check(self.archive, BOARD)["stages"]["power"]["verdict"], "PASS")
        self.plan.write_bytes(self.plan.read_bytes() + b"\n")
        with self.assertRaisesRegex(ValueError, "test plan"):
            bench.check(self.archive, BOARD)

    def test_preflight_rejects_repeated_stage(self):
        self.completed()
        error = self.command("preflight", "--stage", "power", "--stage", "power", code=2)
        self.assertIn("at most once", error)

    def test_fan_duty_can_confirm_both_endpoints_with_uncertainty(self):
        plan = self.completed()
        plan["FAN1"]["levels_pct"] = ["0.1", "99.9", "0.1"]
        self.plan.write_text(json.dumps(plan))
        self.assertEqual(prepare.preflight(self.archive, BOARD, 1)["status"], "PLAN_VALID")
        for off, on in (("0.099", "99.9"), ("0.1", "99.901")):
            plan["FAN1"]["levels_pct"] = [off, on, "0.1"]
            self.plan.write_text(json.dumps(plan))
            with self.subTest(off=off, on=on), self.assertRaisesRegex(ValueError, "FAN1"):
                prepare.preflight(self.archive, BOARD, 1)

    def test_limits_and_source_must_be_usable(self):
        original = self.completed()
        cases = (("power", "limits_v", {}), ("manual", "limits_v", {"GPIO0": ["0", "5"]}),
                 ("rtc", "max_error_ms", True), ("reset", "max_gap_ms", "1"),
                 ("reset", "channels", {}), ("ota", "slot", "factory"), ("ota", "min_pulse_ms", "0"),
                 ("FAN1", "levels_pct", ["40", "10", "0"]), ("FAN2", "min_off_ms", 3),
                 ("bus", "max_reconnect_to_sample_ms", False), ("sensor", "signal", "climate.co2_ppm"),
                 ("sensor", "source", "SHT4x@ch9/0x44"), ("sensor", "source", "SHT4x@ch0/0x62"))
        for stage, key, value in cases:
            plan = deepcopy(original)
            plan[stage][key] = value
            self.plan.write_text(json.dumps(plan))
            with self.subTest(stage=stage, key=key), self.assertRaisesRegex(ValueError, stage):
                prepare.preflight(self.archive, BOARD, 1)

    def test_wrong_profile_invalid_or_private_image_creates_no_files(self):
        signed = DEV + b"GROVA-OTA:1:" + b"a"*64 + b"\0"
        for raw in (b"unrelated", ota_image(), ota_image(identity=DEV)[:-1], ota_image(identity=signed),
                    ota_image(identity=b"\x1eGROVA-FOUNDER-S3:access-lab.20261224.567\0"),
                    ota_image(identity=b"\x1eGROVA-FOUNDER-S3:v1.0.0\0")):
            self.application.write_bytes(raw)
            self.command("init", "--application", self.application, code=2)
            self.assertFalse(self.archive.exists())

    def test_rejects_bad_board_revision_and_changed_image(self):
        for board, revision in (("bad", 1), (BOARD, -1), (BOARD, 65535), (BOARD, True)):
            with self.assertRaises(ValueError):
                prepare.prepare(self.archive, self.application, board, revision)
            self.assertFalse(self.archive.exists())
        self.completed()
        for board, revision in (("grova-core-112233445566", 1), (BOARD, 2)):
            with self.assertRaises(ValueError):
                prepare.preflight(self.archive, board, revision)
        other = ota_image(identity=DEV.replace(b"567", b"568"))
        (self.archive / "firmware.bin").write_bytes(other)
        self.assertIn("application", self.command("preflight", code=2))

    def test_no_overwrite_and_rollback_on_write_error(self):
        original = Path.open
        def fail(path, *args, **kwargs):
            if path.name == "rtc.json":
                raise OSError("simulated write error")
            return original(path, *args, **kwargs)
        with patch.object(Path, "open", fail), self.assertRaisesRegex(OSError, "simulated"):
            prepare.prepare(self.archive, self.application, BOARD, 1)
        self.assertFalse(self.archive.exists())
        self.archive.mkdir()
        self.plan.write_text("existing work")
        self.command("init", "--application", self.application, code=2)
        self.assertEqual(self.plan.read_text(), "existing work")
        self.assertEqual(list(self.archive.iterdir()), [self.plan])


if __name__ == "__main__":
    unittest.main()
