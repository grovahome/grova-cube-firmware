"""Recompute synthetic Founder evidence from local files, with no board or HTTP fixture."""

from copy import deepcopy
import hashlib
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

from check_ota_test import BOARD, STATUS, ota_image
from fan_stall_test import snapshots
import rtc_retention_test as clock
import sensor_recovery_test as sensor
import check_founder_bench as bench
import board_acceptance
import configuration_backup as backup
from firmware_image import verify_ota_image


def save(path, data):
    raw = data if isinstance(data, bytes) else json.dumps(data).encode()
    path.write_bytes(raw)
    return hashlib.sha256(raw).hexdigest()


ROM = (b"ESP-ROM:esp32s3-20210327\r\nBuild:Mar 27 2021\r\n"
       b"rst:0x1 (POWERON),boot:0x0 (DOWNLOAD(USB/UART0))\r\nwaiting for download\r\n")


class BenchTest(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name)
        raw = ota_image(identity=b"\x1eGROVA-FOUNDER-S3:v1.0.0\0")
        digest = save(self.root / "firmware.bin", raw)
        self.identity = dict(cube_id=BOARD, chip_revision=1, firmware_image_sha256=raw[-32:].hex(),
                             firmware_version="v1.0.0")
        self.channels = sorted(bench.FOUNDER_OUTPUT_IDS)
        level = dict(channels={port: ["0.1", "4.9", "0.1"] for port in self.channels},
                     max_gap_ms="102", min_pulse_ms="103", time_uncertainty_ms="1")
        guard = dict(levels_pct=["0.10", "0.5", "0.05"], max_cutoff_ms="3101", max_gap_ms="12",
                     time_uncertainty_ms="1", min_off_ms="500")
        recovery = dict(source=sensor.SOURCE, signal=sensor.SIGNAL, max_loss_to_sample_ms=3750,
                        max_reconnect_to_sample_ms=1750)
        self.plan = dict(cube_id=BOARD, chip_revision=1, application_sha256=digest, fixture="test-1",
                         power=dict(limits_v=dict(H2_1=["4.8", "5.2"], H2_2=["4.8", "5.2"],
                                                  H2_3=["-0.1", "0.1"], U10_VIN=["4.8", "5.2"],
                                                  U10_EN=["2", "5.2"], **{"3V3": ["3.2", "3.4"]})),
                         manual=dict(limits_v=dict(GPIO0=["-0.1", "0.4"], GPIO46=["-0.1", "0.4"])),
                         reset=level, rtc=dict(min_duration_ms=3600000, max_error_ms=1100),
                         sensor=recovery, bus=recovery, FAN1=guard, FAN2=guard, ota=dict(level, slot="ota_1"))
        self.digest = save(self.root / "plan.json", self.plan)

    def put(self, name, **fields):
        folder = self.root / name
        folder.mkdir(exist_ok=True)
        save(folder / "record.json", dict(cube_id=BOARD, plan_sha256=self.digest, instrument="scope-1",
                                           date="2026-12-24", **fields))

    def patch(self, name, **fields):
        path = self.root / name / "record.json"
        save(path, dict(json.loads(path.read_text()), **fields))

    def check(self):
        return bench.check(self.root, BOARD)

    def cli(self, code, *options):
        result = subprocess.run([sys.executable, bench.__file__, self.root, "--board-id", BOARD, *options],
                                capture_output=True, text=True)
        self.assertEqual(result.returncode, code, result.stderr)
        return json.loads(result.stdout) if result.stdout else None

    def power(self, supply="3.3"):
        measured = {pin: ["5", "0.01"] for pin in bench.RAILS}
        measured.update({"3V3": [supply, "0.01"], "H2_3": ["0", "0.01"]})
        self.put("power", h2="1-2", external_power_connected=False, u10_enable_circuit="fixture-R24",
                 measured_v=measured)

    def manual(self, gpio46="0.1", rom=ROM):
        folder = self.root / "manual"
        folder.mkdir(exist_ok=True)
        self.put("manual", entry="manual_boot_reset", automatic_reset=False, rtc_int_r58_circuit="fixture-R58",
                 measured_v=dict(GPIO0=["0", "0.01"], GPIO46=[gpio46, "0.01"]),
                 reset_release_ms=["0", "1"], simultaneous_measurement_ms=["-1", "2"],
                 rom_sha256=save(folder / "rom.log", rom))

    def status(self, name, **samples):
        folder = self.root / name
        folder.mkdir(exist_ok=True)
        return {key: save(folder / (key + ".json"), dict(sample, **self.identity))
                for key, sample in samples.items()}

    def rtc(self):
        self.put("rtc", status_sha256=self.status("rtc", before=clock.status(False), after=clock.status(True)),
                 reference_clock="clock-1", reference_ms=3613000, uncertainty_ms=100,
                 power_off_ms=3600200, power_off_uncertainty_ms=200)

    def interruption(self, name, start, failures, *, boot="12"*8):
        first, lost, last = sensor.status(start), dict(sensor.status(start + 4), devices=[]), sensor.status(start + 8)
        for sample in (first, lost, last):
            sample["boot_session_id"] = boot
        for sample in (lost, last):
            sample["i2c_root_scan"]["transport_failure_count"] += failures
        last["i2c_root_scan"]["completed_count"] += 1
        hashes = self.status(name, before=first, lost=lost, after=last)
        descriptors = {key: save(self.root / name / (key + "-descriptors.json"), sensor.descriptor(sample))
                       for key, sample in (("before", first), ("after", last))}
        reconnect = (start + 6) * 1000
        self.put(name, intervention="test", sensor_id="test", status_sha256=hashes, descriptor_sha256=descriptors,
                 reconnect_uptime_ms=[reconnect, reconnect + 100])

    def off_trace(self, name, last=3000):
        rows = [",".join(["time_ms", *self.channels])]
        rows.extend(str(tick) + ",0"*7 for tick in range(-1000, last + 1, 100))
        return save(self.root / name / "outputs.csv", "\n".join(rows).encode())

    def reset(self):
        before = snapshots()[0]
        after = dict(deepcopy(before), boot_session_id="cd"*8, reset_reason="EXTERNAL", uptime_s=2)
        hashes = self.status("reset", before=before, after=after)
        self.put("reset", **self.plan["reset"], reset_reason="EXTERNAL", reset_release_ms=["0", "5"],
                 before=dict(sha256=hashes["before"], capture_ms=["-550", "-450"], boot_session_id="ab"*8),
                 after=dict(sha256=hashes["after"], capture_ms=["2100", "2300"], boot_session_id="cd"*8),
                 trace_sha256=self.off_trace("reset"))

    def fan(self, name):
        samples = dict(zip(("before", "running", "fault"), snapshots(name)))
        boot = ("fa" if name == "FAN1" else "fb") * 8
        for sample in samples.values():
            sample["boot_session_id"] = boot
        hashes = self.status(name, **samples)
        rows = [f"time_ms,{name}"]
        for stamp in range(-500, 11001, 10):
            step = 1 + (stamp - 1000) // 250 if 1000 <= stamp < 9000 else 0
            rows.append(f"{stamp},{step * 200 / 255:.3f}")
        trace = save(self.root / name / "trace.csv", "\n".join(rows).encode())
        windows = {key: dict(sha256=hashes[key], capture_ms=[str(at - 10), str(at + 10)])
                   for key, at in zip(samples, (0, 5000, 10000))}
        self.put(name, fan=name, load="fixture", intervention="test", loss_ms=["5900", "5910"],
                 boot_session_id=boot, trace_sha256=trace, **windows)

    def ota(self):
        folder = self.root / "ota"
        folder.mkdir()
        image = verify_ota_image(self.root / "firmware.bin")
        save(folder / "candidate.bin", ota_image(identity=b"\x1eGROVA-FOUNDER-S3:v1.1.0\0"))
        candidate = verify_ota_image(folder / "candidate.bin")
        equipment = dict(format="grova-core-equipment", version=1, hardware_profile=STATUS["hardware_profile"],
                         firmware_version=image["firmware_version"], configuration=dict(revision=0, equipment=[], fan_ports=[]))
        virtual = dict(format="grova-virtual-climate", controller=BOARD.removeprefix("grova-core-"),
                       version=1, next_id=1, items=[])
        dashboard = dict(version=1, revision=0, layout=None)
        usage = {port: dict(starts=0, on_ms=0) for port in self.channels}
        before = dict(self.identity, application_sha256=image["application_sha256"],
                      firmware_elf_sha256=image["firmware_elf_sha256"], hardware_profile=STATUS["hardware_profile"],
                      firmware_ota=dict(running_slot="ota_1", state="valid", sdk_only=True),
                      boot_session_id="01"*8, checked_chip_revision=1, ota_failure_count=0, ota_ready=True,
                      healthy=True, settings_ok=True, paused=True, all_outputs_off=True,
                      analog_setpoints_v={"0_10V_OUT_1": 0, "0_10V_OUT_2": 0},
                      schedule_resume_pending=False, schedule_run_enabled=False, pause_save_failed=False,
                      idle_counters=dict(output_command_usage=usage,
                                         timed_digital_cutoff=dict(deadline_count=0, last_lag_us=0, max_lag_us=0)),
                      equipment_revision=0, virtual_sensors_revision=4, dashboard_layout_revision=0,
                      equipment_sha256=backup.equipment_digest(equipment, 0, image["firmware_version"]),
                      virtual_sensors_sha256=backup.virtual_sensor_digest(virtual, BOARD),
                      dashboard_layout_sha256=backup.dashboard_layout_digest(dashboard))
        backup.write_backup(folder / "backup.zip", before, equipment, virtual, dashboard)
        failed = dict(before, ota_failure_count=1, ota_last_error="RECEIVE", size_matched_local_candidate=candidate,
                      ota_last_failed_transfer=dict(written_bytes=12, total_bytes=candidate["application_bytes"]))
        receipts = dict(before=before, failed=failed, recovered=dict(before, boot_session_id="02"*8))
        hashes = {name: save(folder / (name + ".json"), receipt) for name, receipt in receipts.items()}
        self.put("ota", before_ms=["-100", "-50"], interrupt_ms=["10", "20"], failed_ms=["50", "100"],
                 recovered_ms=["2000", "2500"], trace_sha256=self.off_trace("ota", 3100),
                 sender_sha256=save(folder / "sender.log", b"fixture transfer\n"), receipt_sha256=hashes,
                 candidate_sha256=candidate["application_sha256"])

    def test_complete_recomputed_dossier_keeps_hardware_open(self):
        required = bench.checklist(self.root, BOARD)["missing_files"]
        self.power()
        self.manual()
        self.rtc()
        self.interruption("sensor", 20, 0)
        self.interruption("bus", 40, 1)
        self.reset()
        self.fan("FAN1")
        self.fan("FAN2")
        self.ota()
        # Compare the initial inventory against the independent full fixture
        # so a required original cannot silently disappear from the checklist.
        self.assertCountEqual(required, (p.relative_to(self.root).as_posix() for p in self.root.glob("*/*")))
        inventory = self.cli(0, "--checklist", "--expect-plan-sha256", self.digest)
        self.assertEqual(inventory["checklist_status"], "FILES_PRESENT")
        self.assertNotIn("evidence_verdict", inventory)
        self.assertEqual(inventory["physical_acceptance"], "OPEN")
        report = self.cli(0)
        self.assertEqual(report["evidence_verdict"], "READY_FOR_REVIEW")
        self.assertEqual(report["physical_acceptance"], "OPEN")
        self.assertTrue(report["stages"]["ota"]["sender_log_requires_review"])
        self.assertEqual(report["stages"]["ota"]["outcome"], "previous_image_running")
        diagnostics = self.cli(0, "--diagnose", "--expect-plan-sha256", self.digest)
        self.assertEqual(diagnostics["unresolved"], [])
        self.assertNotIn("evidence_verdict", diagnostics)
        self.assertEqual(diagnostics["physical_acceptance"], "OPEN")
        self.manual("0.4")
        self.assertEqual(self.cli(2)["evidence_verdict"], "INCONCLUSIVE")
        self.power("0")
        self.assertEqual(self.cli(1)["evidence_verdict"], "FAIL")
        # A nonempty file is sufficient only for the inventory.
        (self.root / "ota" / "backup.zip").write_bytes(b"unfinished")
        self.assertEqual(bench.checklist(self.root, BOARD)["checklist_status"], "FILES_PRESENT")
        self.assertIsNone(self.cli(2))

    def test_diagnostics_collect_multiple_unrelated_errors_without_discarding_measurements(self):
        self.power("0")
        self.manual(rom=ROM * 2)
        self.rtc()
        self.patch("rtc", power_off_ms=3600000)
        self.interruption("sensor", 20, 0)
        self.interruption("bus", 40, 0)
        self.fan("FAN1")
        self.patch("FAN1", instrument="")
        self.fan("FAN2")
        self.patch("FAN2", plan_sha256="0" * 64)
        self.assertIsNone(self.cli(2))
        self.assertIsNone(self.cli(2, "--diagnose", "--expect-plan-sha256", "0" * 64))
        self.assertIsNone(self.cli(2, "--diagnose", "--checklist"))
        report = self.cli(2, "--diagnose")
        self.assertEqual(report["unresolved"], [name for name in bench.STAGES if name != "sensor"])
        stages = report["stages"]
        self.assertEqual(stages["power"]["review"]["3V3"]["verdict"], "FAIL")
        self.assertEqual(stages["manual"]["review"], {"rom_download_recognized": False})
        self.assertEqual(stages["rtc"]["review"]["power_off_range_ms"], [3599800, 3600200])
        self.assertFalse(stages["bus"]["review"]["bus_change_observed"])
        self.assertEqual(stages["reset"], {"verdict": "MISSING"})
        self.assertEqual(stages["FAN1"]["verdict"], "INVALID")
        self.assertIn("instrument", stages["FAN1"]["error"])
        self.assertIn("test plan", stages["FAN2"]["error"])

    def test_diagnostics_flag_both_members_of_each_conflict_and_keep_strict_checks(self):
        self.interruption("sensor", 20, 1)
        self.interruption("bus", 20, 1)
        self.reset()
        self.ota()
        self.patch("ota", trace_sha256=self.off_trace("ota"))
        report = self.cli(2, "--diagnose")
        for name in ("reset", "ota", "sensor", "bus"):
            self.assertEqual(report["stages"][name]["verdict"], "CONFLICT")
            self.assertEqual(report["stages"][name]["individual_verdict"], "PASS")
            self.assertIn(name, report["unresolved"])
        with self.assertRaisesRegex(ValueError, "distinct loss observations"):
            self.check()

    def test_diagnostics_name_measured_trace_channel_and_missed_recovery_limit(self):
        self.reset()
        path = self.root / "reset" / "outputs.csv"
        trace = path.read_bytes().replace(b"100,0,0", b"100,5,0")
        self.patch("reset", trace_sha256=save(path, trace))
        self.interruption("sensor", 20, 1)
        self.patch("sensor", reconnect_uptime_ms=[25800, 25900])
        self.interruption("bus", 23, 1)
        stages = self.cli(2, "--diagnose")["stages"]
        self.assertEqual(stages["reset"]["review"]["trace_reason"], "energized_sample")
        self.assertEqual(list(stages["reset"]["review"]["channels"]), [self.channels[0]])
        self.assertEqual(stages["sensor"]["review"]["reconnect_to_sample_ms"]["limit"], 1750)
        self.assertTrue(stages["bus"]["review"]["prior_recovery_order_uncertain"])

    def test_board_report_keeps_shared_and_unassigned_items_and_separates_archives(self):
        self.power()
        second = board_acceptance.WORKLOAD_BOARD
        pending = {key: {"priority": level} for key, level in
                   (("TEST-004", "P0"), ("PERF-003", "P0"), ("SENS-002", "P1"), ("REF-001", "P3"))}
        assignments = {BOARD: ["SENS-002"], second: ["SENS-002"]}
        report = board_acceptance.overview([(BOARD, self.root), (second, self.root)], assignments, pending)
        first_view, other = (report["boards"][b] for b in (BOARD, second))
        self.assertEqual(first_view["open"], ["TEST-004", "SENS-002"])
        self.assertEqual(other["open"], ["PERF-003", "TEST-004", "SENS-002"])
        self.assertEqual(other["workload_stages"], ["72h", "7d", "30d"])
        self.assertEqual(report["open_count"], 4)
        self.assertEqual(report["unassigned"], ["REF-001"])
        self.assertEqual(first_view["bench"]["status"], "ISSUES")
        self.assertEqual(first_view["bench"]["stages"]["power"], "PASS")
        self.assertEqual(other["bench"]["status"], "INVALID")
        self.assertNotIn("stages", other["bench"])
        self.assertEqual(other["bench"]["unresolved"], list(bench.STAGES))
        self.assertEqual(report["physical_acceptance"], "OPEN")

    def test_board_report_cli_and_invalid_allocation(self):
        second = board_acceptance.WORKLOAD_BOARD
        args = [sys.executable, board_acceptance.__file__, "--board", BOARD, "-", "--board", second, "-"]
        report = json.loads(subprocess.check_output(args))
        self.assertEqual(report["boards"][BOARD]["bench"]["status"], "NOT_SUBMITTED")
        ids = sorted(report["items"])
        self.assertEqual(report["open_count"], len(ids))
        self.assertEqual(sorted(report["unassigned"] + report["boards"][second]["open"]), ids)
        invalid = subprocess.run([*args[:-1], self.root], capture_output=True)
        self.assertEqual(invalid.returncode, 2)
        self.assertEqual(json.loads(invalid.stdout)["boards"][second]["bench"]["status"], "INVALID")
        allocation = self.root / "assign.json"
        allocation.write_text('{"' + BOARD + '":[],"' + BOARD + '":[]}')
        result = subprocess.run([*args, "--assignments", allocation], capture_output=True)
        self.assertEqual((result.returncode, result.stdout), (2, b""))
        pending = {"PERF-003": {"priority": "P0"}, "TEST-004": {"priority": "P0"}}
        for allocation in ({second: []}, {BOARD: ["unknown"]}, {BOARD: ["TEST-004"] * 2},
                           {BOARD: ["PERF-003"]}, {BOARD: {}}, {BOARD: [None]}):
            with self.subTest(allocation=allocation), self.assertRaises(ValueError):
                board_acceptance.overview([(BOARD, "-")], allocation, pending)
        for alias in (BOARD, BOARD.lower(), "unknown"):
            with self.subTest(alias=alias), self.assertRaises(ValueError):
                board_acceptance.overview([(BOARD, "-"), (alias, "-")], {}, pending)

    def test_checklist_keeps_independent_gaps_visible_without_writing(self):
        self.plan["bus"] = dict(self.plan["bus"], source="AHT20@ch0/0x38")
        self.plan["rtc"]["min_duration_ms"] = 0
        self.plan["power"]["limits_v"]["U10_EN"][0] = None
        self.digest = save(self.root / "plan.json", self.plan)
        (self.root / "sensor").mkdir()
        (self.root / "sensor" / "lost.json").touch()
        (self.root / "sensor" / "after.json").mkdir()
        (self.root / "FAN1").write_text("wrong path type")
        before = sorted(self.root.rglob("*"))
        report = self.cli(2, "--checklist")
        self.assertEqual(report["checklist_status"], "INCOMPLETE")
        self.assertEqual(set(report["plan_errors"]), {"rtc", "power"})
        self.assertEqual(report["missing_plan_fields"], ["power.limits_v.U10_EN"])
        self.assertEqual(set(report["invalid_paths"]), {"sensor/lost.json", "sensor/after.json", "FAN1"})
        self.assertIn("sensor/before-descriptors.json", report["missing_files"])
        self.assertNotIn("bus/before-descriptors.json", report["missing_files"])
        self.assertIn("bus/lost.json", report["missing_files"])
        self.assertIn("manual/rom.log", report["missing_files"])
        self.assertIn("ota/candidate.bin", report["missing_files"])
        self.assertIn("FAN2/trace.csv", report["missing_files"])
        self.assertIsNone(self.cli(2, "--checklist", "--expect-plan-sha256", "0"*64))
        self.assertEqual(sorted(self.root.rglob("*")), before)

    def test_checklist_tracks_descriptor_requirements_as_source_is_selected(self):
        for source, required in ((None, False), ("SCD41@root0/0x62", True), ("BME280@ch1/0x76", False)):
            self.plan["sensor"]["source"] = source
            save(self.root / "plan.json", self.plan)
            report = bench.checklist(self.root, BOARD)
            with self.subTest(source=source):
                self.assertEqual("sensor.source" in report["missing_plan_fields"], source is None)
                for capture in ("before", "after"):
                    self.assertEqual(f"sensor/{capture}-descriptors.json" in report["missing_files"], required)

    def test_checklist_does_not_follow_linked_stages_or_files(self):
        self.power()
        try:
            (self.root / "manual").symlink_to(self.root / "power", target_is_directory=True)
            (self.root / "rtc").mkdir()
            (self.root / "rtc" / "before.json").symlink_to(self.root / "power" / "record.json")
        except (NotImplementedError, OSError) as error:
            self.skipTest(f"Local symlinks unavailable: {error}")
        report = bench.checklist(self.root, BOARD)
        self.assertEqual(set(report["invalid_paths"]), {"manual", "rtc/before.json"})
        self.assertNotIn("power/record.json", report["missing_files"])

    def test_missing_and_power_boundaries(self):
        self.power("3.21")
        report = self.cli(2)
        self.assertEqual(report["evidence_verdict"], "INCOMPLETE")
        self.assertEqual(report["stages"]["power"]["verdict"], "PASS")
        self.assertEqual(report["stages"]["ota"]["verdict"], "MISSING")
        self.power("3.2")
        self.assertEqual(self.check()["stages"]["power"]["verdict"], "INCONCLUSIVE")
        self.power("0")
        self.assertEqual(self.cli(1)["evidence_verdict"], "FAIL")
        for bad in (dict(h2="1-2-3"), dict(h2="2-3"), dict(external_power_connected=0),
                    dict(measured_v={}), dict(plan_sha256="a"*64), dict(instrument=" "), dict(date="2026-02-29")):
            self.power()
            self.patch("power", **bad)
            with self.subTest(bad=bad), self.assertRaises(ValueError):
                self.check()

    def test_only_submitted_stages_require_exact_plan_fields(self):
        self.plan["rtc"]["min_duration_ms"] = None
        self.digest = save(self.root / "plan.json", self.plan)
        self.power()
        report = self.check()
        self.assertEqual(report["stages"]["rtc"]["verdict"], "MISSING")
        self.assertEqual(report["stages"]["power"]["verdict"], "PASS")

        self.plan["power"]["limit_v"] = self.plan["power"]["limits_v"]
        self.digest = save(self.root / "plan.json", self.plan)
        self.power()
        with self.assertRaisesRegex(ValueError, "power: .*unexpected"):
            self.check()

    def test_compare_plan_with_independently_retained_digest(self):
        recorded = self.digest
        self.power()
        report = self.cli(2, "--expect-plan-sha256", recorded)
        self.assertEqual(report["plan_sha256"], recorded)
        self.assertEqual(report["stages"]["power"]["verdict"], "PASS")
        # A re-saved plan and a correspondingly updated worksheet still agree
        # with each other, but no longer match the reference kept off the bench.
        path = self.root / "plan.json"
        self.digest = save(path, path.read_bytes() + b"\n")
        self.power()
        self.assertEqual(self.check()["stages"]["power"]["verdict"], "PASS")
        self.assertIsNone(self.cli(2, "--expect-plan-sha256", recorded))
        for expected in (recorded, "", "bad digest"):
            with self.subTest(expected=expected), self.assertRaisesRegex(ValueError, "plan.json"):
                bench.check(self.root, BOARD, expected_plan_sha256=expected)

    def test_voltage_bands_cannot_reclassify_a_dead_rail_or_high_strap(self):
        self.power()
        self.manual()
        for stage, pin, reading in (("power", "U10_EN", "0"), ("power", "H2_3", "5"), ("manual", "GPIO0", "3.3")):
            path = self.root / stage / "record.json"
            original = path.read_bytes()
            data = json.loads(original)
            data["measured_v"][pin][0] = reading
            save(path, data)
            self.assertEqual(self.check()["stages"][stage]["verdict"], "FAIL")
            path.write_bytes(original)
        for stage, pin in (("manual", "GPIO0"), ("power", "H2_3"), ("power", "U10_EN"), ("power", "3V3")):
            plan = deepcopy(self.plan)
            plan[stage]["limits_v"][pin] = ["0", "5"]
            digest = save(self.root / "plan.json", plan)
            self.patch("manual", plan_sha256=digest)
            self.patch("power", plan_sha256=digest)
            with self.subTest(stage=stage, pin=pin), self.assertRaisesRegex(ValueError, stage):
                self.check()

    def test_manual_recovery_requires_both_lows_and_one_rom_boot(self):
        self.manual("3.3")
        self.assertEqual(self.check()["stages"]["manual"]["verdict"], "FAIL")
        for raw in (ROM * 2, ROM.replace(b"POWERON", b"USB_RESET"), b"waiting for download\n"):
            self.manual(rom=raw)
            self.assertEqual(self.check()["stages"]["manual"]["verdict"], "INCONCLUSIVE")
        for bad in (dict(automatic_reset=True), dict(entry="auto"), dict(rom_sha256="0"*64),
                    dict(reset_release_ms=["0", "3"])):
            self.manual()
            self.patch("manual", **bad)
            with self.subTest(bad=bad), self.assertRaises(ValueError):
                self.check()

    def test_distinct_bus_fault_and_bounded_sensor_recovery(self):
        self.interruption("sensor", 20, 0)
        self.interruption("bus", 20, 0)
        with self.assertRaisesRegex(ValueError, "distinct"):
            self.check()
        self.interruption("bus", 40, 0)
        self.assertEqual(self.check()["stages"]["bus"]["verdict"], "INCONCLUSIVE")
        for limit, expected in ((3750, "PASS"), (3749, "INCONCLUSIVE"), (2750, "FAIL")):
            self.plan["sensor"]["max_loss_to_sample_ms"] = limit
            self.digest = save(self.root / "plan.json", self.plan)
            self.interruption("sensor", 20, 0)
            self.interruption("bus", 40, 1)
            self.assertEqual(self.check()["stages"]["sensor"]["verdict"], expected)

    def test_shifted_loss_with_shared_recovery_is_one_outage(self):
        for stage in ("sensor", "bus"):
            self.interruption(stage, 20, 1)
        folder = self.root / "bus"
        lost = json.loads((folder / "lost.json").read_bytes())
        lost["uptime_s"] += 1
        record = json.loads((folder / "record.json").read_bytes())
        record["status_sha256"]["lost"] = save(folder / "lost.json", lost)
        save(folder / "record.json", record)
        with self.assertRaisesRegex(ValueError, "distinct loss observations"):
            self.check()

    def test_recovery_must_precede_the_other_loss_in_either_order(self):
        for first, second in (("sensor", "bus"), ("bus", "sensor")):
            self.interruption(first, 20, 1)  # recovers at 27.750 s
            self.interruption(second, 22, 1)
            with self.assertRaisesRegex(ValueError, "distinct loss observations"):
                self.check()
            self.interruption(second, 23, 1)  # loss somewhere in second 27
            later = self.check()["stages"][second]
            self.assertTrue(later["prior_recovery_order_uncertain"])
            self.assertEqual(later["verdict"], "INCONCLUSIVE")
            self.interruption(second, 24, 1)  # loss no earlier than 28.000 s
            self.assertEqual(self.check()["stages"][second]["verdict"], "PASS")

    def test_loss_comparison_handles_millis_wrap_and_separate_boots(self):
        start = (2**32 // 1000) - 6
        self.interruption("sensor", start, 1)
        self.interruption("bus", start + 2, 1)
        with self.assertRaisesRegex(ValueError, "distinct loss observations"):
            self.check()
        self.interruption("bus", start, 1, boot="34"*8)
        self.assertEqual(self.check()["stages"]["bus"]["verdict"], "PASS")

    def test_rtc_requires_independent_off_interval_and_one_application(self):
        self.rtc()
        self.patch("rtc", power_off_ms=3600000)
        self.assertEqual(self.check()["stages"]["rtc"]["verdict"], "INCONCLUSIVE")
        self.patch("rtc", power_off_ms=3700000)
        with self.assertRaisesRegex(ValueError, "cannot fit"):
            self.check()
        self.identity["firmware_image_sha256"] = "a2"*32
        self.rtc()
        with self.assertRaisesRegex(ValueError, "running application"):
            self.check()

    def test_intervention_time_and_sensor_identity(self):
        self.interruption("sensor", 20, 0)
        for start, expected in ((26000, "PASS"), (25999, "INCONCLUSIVE"), (25800, "FAIL")):
            self.patch("sensor", reconnect_uptime_ms=[start, start + 100])
            self.assertEqual(self.check()["stages"]["sensor"]["verdict"], expected)
        self.patch("sensor", reconnect_uptime_ms=[24999, 27000])
        with self.assertRaisesRegex(ValueError, "reconnect window"):
            self.check()
        self.interruption("sensor", 20, 0)
        path = self.root / "sensor" / "after-descriptors.json"
        changed = json.loads(path.read_text())
        changed["items"][0]["replacements_since_boot"] += 1
        hashes = json.loads((path.parent / "record.json").read_text())["descriptor_sha256"]
        self.patch("sensor", descriptor_sha256=dict(hashes, after=save(path, changed)))
        with self.assertRaisesRegex(ValueError, "replacement"):
            self.check()

    def test_cross_run_reuse_and_wrong_board(self):
        self.reset()
        self.ota()
        with self.assertRaisesRegex(ValueError, "commissioned"):
            bench.check(self.root, "grova-core-112233445566")
        self.patch("ota", trace_sha256=self.off_trace("ota"))
        with self.assertRaisesRegex(ValueError, "independent traces"):
            self.check()

    def test_two_fans_cannot_claim_the_same_boot_interval(self):
        self.fan("FAN1")
        self.fan("FAN2")
        folder = self.root / "FAN2"
        record = json.loads((folder / "record.json").read_text())
        record["boot_session_id"] = "fa"*8
        for phase in ("before", "running", "fault"):
            path = folder / (phase + ".json")
            sample = dict(json.loads(path.read_text()), boot_session_id=record["boot_session_id"])
            record[phase]["sha256"] = save(path, sample)
        save(folder / "record.json", record)
        with self.assertRaisesRegex(ValueError, "simultaneous"):
            self.check()

    def test_original_bytes_and_predeclared_limits(self):
        self.reset()
        self.patch("reset", min_pulse_ms="150")
        with self.assertRaisesRegex(ValueError, "thresholds"):
            self.check()
        self.reset()
        self.ota()
        self.patch("ota", failed_ms=["10", "15"])
        with self.assertRaisesRegex(ValueError, "windows"):
            self.check()
        self.patch("ota", failed_ms=["50", "100"])
        for name in ("before.json", "sender.log", "outputs.csv"):
            path = self.root / "ota" / name
            raw = path.read_bytes()
            path.write_bytes(raw + b"\n")
            with self.subTest(file=name), self.assertRaises(ValueError):
                self.check()
            path.write_bytes(raw)
        self.fan("FAN2")
        (self.root / "FAN2" / "running.json").write_text("{}")
        self.assertIsNone(self.cli(2))


if __name__ == "__main__":
    unittest.main()
