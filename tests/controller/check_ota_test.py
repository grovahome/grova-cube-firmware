"""Test the Founder OTA status check without contacting a controller."""

from contextlib import contextmanager
from http.server import BaseHTTPRequestHandler, HTTPServer
import hashlib
import io
import json
from pathlib import Path
import shutil
import struct
import subprocess
import sys
import tempfile
import unittest
from threading import Thread
from zipfile import ZipFile
from unittest.mock import call, patch

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "tools"))
import check_ota
from create_ota_catalog import create_catalog
from manifest_signature import FIRST_FLASH_SIGNATURE_NAMESPACE, OTA_SIGNATURE_NAMESPACE
from verify_soak_update import verify_postflight_image
import preview_configuration as preflight
import configuration_backup as bundles
from firmware_image import verify_ota_image


BOARD = "grova-core-001122AABBCC"
VIRTUAL_ITEM = {"id": 1, "name": "private-zone", "temperature_source": "SHT4x@ch0/0x44",
                "humidity_source": "SHT4x@ch1/0x44", "source": "virtual/001122AABBCC/1",
                "token_high": 0, "token_low": 0}
ELF_SHA256 = "a1" * 32
STATUS = {
    "cube_id": BOARD,
    "hardware_profile": "grova_founder_s3",
    "firmware_build_env": "grova_founder_s3",
    "ota_ready": True,
    "rest_mode": {"enabled": True},
    "outputs": [{"id": port, "percent": 0} for port in
                ("0_10V_OUT_2", "0_10V_OUT_1", "OUT12_2", "OUT5_1", "OUT12_1")],
    "fan1": {"current_pct": 0},
    "fan2": {"current_pct": 0},
    "equipment_revision": 0,
    "firmware_version": "founder-dev.test",
    "firmware_elf_sha256": ELF_SHA256,
    "ip": "192.0.2.1",
}


def ota_image(chip_id=9, descriptor_magic=0xabcd5432, elf=bytes.fromhex(ELF_SHA256), identity=b""):
    header = bytearray(24)
    header[0:2] = b"\xe9\x02"
    struct.pack_into("<I", header, 4, 0x40378000)
    header[12:14] = chip_id.to_bytes(2, "little")
    header[23] = 1
    descriptor = bytearray(256)
    struct.pack_into("<I", descriptor, 0, descriptor_magic)
    descriptor[144:176] = elf
    data = bytes(header)
    checksum = 0xef
    for address, payload in ((0x3c000020, descriptor + identity), (0x40378000, b"code")):
        payload += bytes(-len(payload) % 4)
        data += struct.pack("<II", address, len(payload)) + payload
        for byte in payload:
            checksum ^= byte
    data = data.ljust(len(data) | 15, b"\x00") + bytes([checksum])
    return data + hashlib.sha256(data).digest()


@contextmanager
def endpoint(routes, boot, *, preview_stats=None):
    received = []
    class Handler(BaseHTTPRequestHandler):
        def log_message(self, *args):
            pass

        def reply(self, data):
            if data is None:
                self.send_error(404)
                return
            raw = json.dumps(data).encode()
            self.send_response(200)
            self.send_header("Content-Length", str(len(raw)))
            self.end_headers()
            self.wfile.write(raw)

        def do_GET(self):
            received.append(("GET", self.path))
            self.reply(routes.get(self.path))

        def do_POST(self):
            request = json.loads(self.rfile.read(int(self.headers["Content-Length"])))
            received.append(("POST", self.path, request))
            scope = {"grova-virtual-climate": "virtual_sensors", "grova-core-equipment": "equipment",
                     "grova-dashboard-layout": "dashboard_layout"}
            if self.path != check_ota.RESTORE_PREVIEW_PATH:
                self.send_error(404)
                return
            name = scope[request["backup"]["format"]]
            extra = {"nvs": preview_stats[name]} if preview_stats and name in preview_stats else {}
            self.reply({"valid": True, "scope": name, "expected_revision": request["expected_revision"],
                        "boot_session_id": boot, **extra})

    with HTTPServer(("127.0.0.1", 0), Handler) as server:
        worker = Thread(target=server.serve_forever, kwargs={"poll_interval": 0.05})
        worker.start()
        try:
            yield f"http://127.0.0.1:{server.server_port}", received
        finally:
            server.shutdown()
            worker.join()


class CheckOtaTest(unittest.TestCase):
    def test_active_ota_hostname_requires_saved_prefix_and_same_board_suffix(self):
        for prefix in ("", "nursery-4", "a", "z" * 24):
            label = (prefix or "GROVA") + "-001122AABBCC"
            status = {**STATUS, "ota_hostname": label, "ota_hostname_prefix": prefix, "ota_hostname_settings_ok": True}
            args = ("--expect-ota-hostname", label)
            code, out, err = self.run_check(status, *args)
            self.assertEqual(code, 0, err)
            self.assertEqual(json.loads(out)["ota_hostname"], label)
            for change in ({"ota_hostname_settings_ok": 1}, {"ota_hostname_settings_ok": False},
                           {"ota_hostname_prefix": "-bad"}, {"ota_hostname_prefix": "queued"},
                           {"ota_hostname": "GROVA-000000000001"}, {"ota_hostname_prefix": "x"*25}):
                self.assertNotEqual(self.run_check({**status, **change}, *args)[0], 0)
            self.assertNotEqual(self.run_check(status, "--expect-ota-hostname", "other-core")[0], 0)
        self.assertNotEqual(self.run_check(STATUS, *args)[0], 0)

    def setUp(self):
        directory = tempfile.TemporaryDirectory()
        self.addCleanup(directory.cleanup)
        self.image = Path(directory.name) / "firmware.bin"

    def run_check(self, status, *options, http_status=200, expect_request=True, equipment=None,
                  virtual=None, dashboard=None, after_status=None, expect_followup=True,
                  host="controller.test", board=BOARD):
        argv = ["check_ota.py", f"http://{host}:8080", "--board-id", board,
                "--revision", "0", *options]
        with (patch.object(sys, "argv", argv),
              patch.object(sys, "stdout", new_callable=io.StringIO) as stdout,
              patch.object(sys, "stderr", new_callable=io.StringIO) as stderr,
              patch.object(check_ota, "HTTPConnection") as connection):
            response = io.BytesIO(status if isinstance(status, bytes) else json.dumps(status).encode("utf-8"))
            response.status = http_status
            response.headers = {"Content-Length": str(response.getbuffer().nbytes)}
            client = connection.return_value
            paths = ["/api/v1/status"]
            responses = [response]
            for path, backup in ((check_ota.EQUIPMENT_PATH, equipment), (check_ota.VIRTUAL_SENSORS_PATH, virtual),
                                 (check_ota.DASHBOARD_LAYOUT_PATH, dashboard)):
                if backup is None:
                    continue
                backup_response = io.BytesIO(backup if isinstance(backup, bytes) else json.dumps(backup).encode("utf-8"))
                backup_response.status = 200
                backup_response.headers = {"Content-Length": str(backup_response.getbuffer().nbytes)}
                responses.append(backup_response)
                paths.append(path)
            if (len(paths) > 1 or "--require-idle-counters" in options) and expect_followup:
                last_status = status if after_status is None else after_status
                last_response = io.BytesIO(json.dumps(last_status).encode("utf-8"))
                last_response.status = 200
                last_response.headers = {"Content-Length": str(last_response.getbuffer().nbytes)}
                responses.append(last_response)
                paths.append("/api/v1/status")
            client.getresponse.side_effect = responses
            try:
                result = check_ota.main()
            except SystemExit as error:
                result = error.code
            if expect_request:
                self.assertEqual(connection.call_args_list,
                                 [call(host, 8080, timeout=5)] * len(paths))
                self.assertEqual(client.request.call_args_list, [call("GET", path) for path in paths])
                self.assertEqual(client.close.call_count, len(paths))
            else:
                connection.assert_not_called()
            return result, stdout.getvalue(), stderr.getvalue()

    def test_local_name_requires_one_stable_ipv4_before_and_after_reads(self):
        label = "nursery-1-001122AABBCC"
        options = ("--verify-local-name", "--expect-ota-hostname", label)
        ip = STATUS["ip"]
        status = {**STATUS, "wifi_connected": True, "wifi_direct": False,
                  "ota_hostname": label, "ota_hostname_prefix": "nursery-1", "ota_hostname_settings_ok": True}
        backup = {"format": "grova-core-equipment", "version": 1,
                  "hardware_profile": "grova_founder_s3", "firmware_version": STATUS["firmware_version"],
                  "configuration": {"revision": 0, "equipment": [], "fan_ports": []}}
        def answers(*addresses):
            return [(check_ota.AF_INET, check_ota.SOCK_STREAM, 6, "", (value, 0)) for value in addresses]
        for bad in (answers(), answers("192.0.2.2"), answers(ip, "192.0.2.2"), OSError("no name")):
            for before in (True, False):
                results = [bad] if before else [answers(ip), bad]
                with self.subTest(before=before, bad=bad), patch.object(check_ota, "getaddrinfo", side_effect=results):
                    result = self.run_check(status, *options, host=ip, expect_request=not before)
                    self.assertEqual(result[:2], (2, ""))
        for change in ({"ip": "192.0.2.2"}, {"ip": None}, {"wifi_connected": 1}, {"wifi_direct": True},
                       {"wifi_direct": 0}, {"cube_id": "grova-core-000000000001"}):
            with self.subTest(change=change), patch.object(check_ota, "getaddrinfo", return_value=answers(ip)):
                result = self.run_check(status, *options, "--equipment", host=ip, equipment=backup,
                                        after_status={**status, **change})
                self.assertEqual(result[:2], (2, ""))
        with patch.object(check_ota, "getaddrinfo", side_effect=[answers(ip, ip), answers(ip)]) as resolve:
            code, out, err = self.run_check(status, *options, "--equipment", host=ip, equipment=backup)
            self.assertEqual(code, 0, err)
            self.assertIs(json.loads(out)["ota_hostname_ipv4_verified"], True)
            self.assertNotIn(ip, out)
            self.assertEqual(resolve.call_args_list, [call(label + ".local.", None, check_ota.AF_INET,
                                                         check_ota.SOCK_STREAM)] * 2)

        archive = self.image.with_suffix(".zip")
        archive.write_bytes(b"prior")
        capture = dict(status, boot_session_id="01"*8, virtual_sensors=dict(settings_ok=True, revision=1))
        registry = dict(format="grova-virtual-climate", version=1, controller=BOARD.removeprefix("grova-core-"),
                        next_id=1, items=[])
        with patch.object(check_ota, "getaddrinfo", side_effect=[answers(ip), answers("192.0.2.2")]):
            code, out, err = self.run_check(capture, *options, "--configuration-backup", str(archive), host=ip,
                                            equipment=backup, virtual=registry,
                                            dashboard=dict(version=1, revision=0, layout=None))
            self.assertIn("local hostname", err)
            self.assertEqual((code, out, archive.read_bytes()), (2, "", b"prior"))

    def test_conflicting_local_label_recovers_after_one_board_is_renamed(self):
        def device(suffix, ip):
            return dict(STATUS, cube_id="grova-core-" + suffix, ip=ip, ota_hostname="rack-" + suffix,
                        ota_hostname_prefix="rack", ota_hostname_settings_ok=True, wifi_connected=True,
                        wifi_direct=False, boot_session_id="01"*8)
        first = device("CCBBAA332211", "192.168.1.97")
        second = device("CCBBAA665544", "192.168.1.98")
        def label(unit):
            return unit["ota_hostname"] + ".local."
        advertised = {label(first): [first["ip"], second["ip"]], label(second): [second["ip"]]}
        def resolve(name, port, family, kind):
            return [(family, kind, 6, "", (ip, 0)) for ip in advertised[name]]
        def verify(unit, *, expected=None, contact=True):
            return self.run_check(unit, "--expect-ota-hostname", expected or unit["ota_hostname"],
                                  "--verify-local-name", host=unit["ip"], board=unit["cube_id"],
                                  expect_request=contact)
        with patch.object(check_ota, "getaddrinfo", side_effect=resolve):
            self.assertEqual(verify(first, contact=False)[:2], (2, ""))
            self.assertEqual(verify(second)[0], 0)
            # A pending rename cannot pass under either the old or the new label.
            pending = dict(first, ota_hostname_prefix="shelf")
            renamed = dict(pending, boot_session_id="02"*8, ota_hostname="shelf-CCBBAA332211")
            advertised[label(renamed)] = [first["ip"]]
            self.assertEqual(verify(pending, contact=False)[:2], (2, ""))
            self.assertEqual(verify(pending, expected=renamed["ota_hostname"])[:2], (2, ""))
            for unit in (renamed, second):
                code, out, err = verify(unit)
                self.assertEqual(code, 0, err)
                self.assertEqual(json.loads(out)["cube_id"], unit["cube_id"])
                self.assertEqual(json.loads(out)["ota_hostname"], unit["ota_hostname"])
            self.assertEqual(verify(renamed, expected=first["ota_hostname"], contact=False)[:2], (2, ""))

    def test_local_name_rejects_malformed_targets_before_io(self):
        label = "GROVA-001122AABBCC"
        with patch.object(check_ota, "getaddrinfo") as resolve:
            for host, candidate in (("controller.test", label), ("0.0.0.0", label), ("224.0.0.1", label),
                                    (STATUS["ip"], None), (STATUS["ip"], "bad.name-001122AABBCC"),
                                    (STATUS["ip"], "rack-001122AABB00"), (STATUS["ip"], "-001122AABBCC")):
                args = ("--expect-ota-hostname", candidate) if candidate else ()
                result = self.run_check(STATUS, "--verify-local-name", *args, host=host, expect_request=False)
                self.assertEqual(result[:2], (2, ""))
            resolve.assert_not_called()

    def test_local_name_read_only_loopback(self):
        label = "GROVA-001122AABBCC"
        routes = {check_ota.STATUS_PATH: {**STATUS, "wifi_connected": True, "wifi_direct": False,
                  "ip": "127.0.0.1", "ota_hostname": label, "ota_hostname_prefix": "",
                  "ota_hostname_settings_ok": True}}
        answer = [(check_ota.AF_INET, check_ota.SOCK_STREAM, 6, "", ("127.0.0.1", 0))]
        with (endpoint(routes, None) as (origin, received),
              patch.object(check_ota, "getaddrinfo", return_value=answer),
              patch.object(sys, "argv", ["check", origin, "--board-id", BOARD, "--revision", "0",
                                         "--verify-local-name", "--expect-ota-hostname", label]),
              patch.object(sys, "stdout", new_callable=io.StringIO) as out):
            self.assertEqual(check_ota.main(), 0)
            self.assertIs(json.loads(out.getvalue())["ota_hostname_ipv4_verified"], True)
            self.assertEqual(received, [("GET", check_ota.STATUS_PATH)])

    def test_nvs_is_sampled_once_per_boot_and_requires_exact_counters(self):
        nvs = dict(used_entries=630, free_entries=0, total_entries=630, namespace_count=12)
        status = dict(STATUS, boot_session_id="ab" * 8, boot_nvs=nvs)
        layout = {"version": 1, "revision": 0, "layout": None}
        def check(**changes):
            return self.run_check(status, "--require-boot-nvs", "--dashboard-layout",
                                  dashboard=layout, after_status={**status, **changes})
        code, output, error = check()
        self.assertEqual((code, error), (0, ""))
        self.assertEqual(json.loads(output)["boot_nvs"], nvs)
        for snapshot in (None, {}, dict(nvs, free_entries=1), dict(nvs, used_entries=False),
                         dict(nvs, namespace_count=631), dict(nvs, namespace_count=-1),
                         dict(nvs, total_entries=2**32), dict(nvs, total_entries=0),
                         dict(nvs, private_field="private-value"), dict(nvs, used_entries=629, free_entries=1)):
            with self.subTest(snapshot=snapshot):
                self.assertEqual(check(boot_nvs=snapshot)[:2], (2, ""))
        self.assertEqual(self.run_check(dict(STATUS, boot_nvs=nvs), "--require-boot-nvs")[:2], (2, ""))
        self.assertNotIn("boot_nvs", json.loads(self.run_check(status)[1]))

    def test_idle_counters_cover_two_observations_with_or_without_exports(self):
        usage = dict(starts=4, on_ms=2**32)
        fan = dict(current_pct=0, commanded_usage_since_boot=usage)
        cutoff = dict(deadline_count=2, last_lag_us=10, max_lag_us=20)
        status = dict(STATUS, boot_session_id="ab"*8, fan1=fan, fan2=fan,
                      outputs=[dict(row, commanded_usage_since_boot=usage) for row in STATUS["outputs"]],
                      timed_digital_cutoff=dict(cutoff, outputs={"OUT5_1": cutoff}))
        flag = "--require-idle-counters"
        code, output, error = self.run_check(status, flag)
        self.assertEqual(code, 0, error)
        observed = json.loads(output)["idle_counters"]
        self.assertEqual(observed["timed_digital_cutoff"], status["timed_digital_cutoff"])
        self.assertEqual(len(observed["output_command_usage"]), 7)
        self.assertNotIn("idle_counters", json.loads(self.run_check(status)[1]))
        layout = dict(version=1, revision=0, layout=None)
        for change in (dict(fan1=dict(fan, commanded_usage_since_boot=dict(usage, starts=5))),
                       dict(fan2=dict(fan, commanded_usage_since_boot=dict(usage, on_ms=2**32+1))),
                       dict(fan1=dict(fan, commanded_usage_since_boot=dict(usage, starts=2**32-1))),
                       dict(fan2=STATUS["fan2"]), dict(outputs=STATUS["outputs"]),
                       dict(timed_digital_cutoff=dict(deadline_count=0, last_lag_us=0, max_lag_us=0)),
                       dict(timed_digital_cutoff=cutoff), dict(timed_digital_cutoff=None)):
            with self.subTest(change=change):
                code, output, error = self.run_check(status, flag, "--dashboard-layout", dashboard=layout,
                                                    after_status=dict(status, **change))
                self.assertEqual((code, output), (2, ""), error)
        too_many = dict(cutoff, deadline_count=5)
        inconsistent = dict(status, timed_digital_cutoff=dict(too_many, outputs={"OUT5_1": too_many}))
        self.assertIn("exceed", self.run_check(inconsistent, flag, expect_followup=False)[2])
        no_start = dict(status, fan1=dict(fan, commanded_usage_since_boot=dict(starts=0, on_ms=1)))
        self.assertIn("without a start", self.run_check(no_start, flag, expect_followup=False)[2])
        self.assertIn("boot session", self.run_check(STATUS, flag, expect_followup=False)[2])

    def test_runtime_diagnostics_receipt_checks_both_status_samples(self):
        runtime = dict(reset_reason="SOFTWARE", task_count=16, free_heap=100000,
                       minimum_free_heap=90000, minimum_free_loop_stack=2100)
        status = {**STATUS, "boot_session_id": "ab" * 8, **runtime}
        layout = {"version": 1, "revision": 0, "layout": None}
        options = ("--expect-reset-reason", "SOFTWARE", "--dashboard-layout")
        final = {**status, "task_count": 17, "free_heap": 95000}
        result, output, error = self.run_check(status, *options, dashboard=layout, after_status=final)
        self.assertEqual((result, error), (0, ""))
        self.assertEqual(json.loads(output)["runtime_diagnostics"], {**runtime, "task_count": 17, "free_heap": 95000})
        lower = dict(final, minimum_free_heap=89000, free_heap=89000, minimum_free_loop_stack=2000)
        result, output, error = self.run_check(status, *options, dashboard=layout, after_status=lower)
        self.assertEqual(result, 0, error)
        self.assertEqual(json.loads(output)["runtime_diagnostics"]["minimum_free_heap"], 89000)
        for key, value in (("boot_session_id", None), ("boot_session_id", "ac" * 8),
                           ("firmware_elf_sha256", None), ("task_count", True), ("task_count", 0),
                           ("free_heap", -1), ("free_heap", 89999), ("minimum_free_heap", 2**32),
                           ("minimum_free_heap", 90001), ("minimum_free_loop_stack", 2101),
                           ("minimum_free_loop_stack", None), ("reset_reason", "WATCHDOG")):
            with self.subTest(key=key, value=value):
                after = {**final, key: value}
                if value is None:
                    del after[key]
                result, output, _ = self.run_check(status, *options, dashboard=layout, after_status=after)
                self.assertEqual((result, output), (2, ""))

    def test_usb_lab_image_is_excluded_from_release_tools(self):
        from package_firmware import application_identity
        data = ota_image(identity=b"\x1eGROVA-FOUNDER-S3:access-lab.20261224.567\0GROVA-PLAN:3\0")
        self.image.write_bytes(data)
        with self.assertRaisesRegex(ValueError, "local USB"):
            verify_ota_image(self.image)
        with self.assertRaisesRegex(ValueError, "local USB"):
            application_identity(data)

    def test_private_usb_payload_rejected_even_with_development_or_missing_version(self):
        from package_firmware import application_identity
        # Synthetic text only. The scanner looks for a complete device PEM block.
        begin = b"-----BEGIN EC PRIVATE KEY-----"
        end = b"-----END EC PRIVATE KEY-----"
        development = b"\x1eGROVA-FOUNDER-S3:founder-dev.test\0GROVA-PLAN:3\0"
        for tag in (development, b""):
            with self.subTest(tag=tag):
                data = ota_image(identity=tag + b"\n".join((begin, b"Zml4dHVyZQ==", end)))
                self.image.write_bytes(data)
                with self.assertRaisesRegex(ValueError, "local USB"):
                    verify_ota_image(self.image)
                with self.assertRaisesRegex(ValueError, "local USB"):
                    application_identity(data)
        # Standalone strings used by a PEM parser do not identify a private image.
        report = application_identity(ota_image(identity=development + begin + b"\0" + end))
        self.assertEqual(report["firmware_version"], "founder-dev.test")

    def test_application_option_checks_embedded_version_and_elf(self):
        self.image.write_bytes(ota_image(identity=b"\x1eGROVA-FOUNDER-S3:founder-dev.test\x00"))
        result, output, error = self.run_check(STATUS, "--application", str(self.image))
        self.assertEqual((result, error), (0, ""))
        self.assertEqual(json.loads(output)["firmware_version"], "founder-dev.test")
        result, output, error = self.run_check(
            {**STATUS, "firmware_version": "founder-dev.other"}, "--application", str(self.image))
        self.assertEqual((result, output), (2, ""))
        self.assertIn("Running firmware version does not match the OTA image", error)

    def test_pump_records_require_verified_journals_and_consistent_export(self):
        records = dict(manual_events=[1, 0], scheduled_runs=[3, 14], pump_budget=[0, 0])
        status = dict(STATUS, boot_session_id="ab" * 8, pump_records=records)
        layout = {"version": 1, "revision": 0, "layout": None}
        def capture(after):
            return self.run_check(status, "--require-pump-records", "--dashboard-layout",
                                  dashboard=layout, after_status=after)
        code, output, error = capture(status)
        self.assertEqual((code, error), (0, ""))
        self.assertEqual(json.loads(output)["pump_records"], records)
        for bad in (None, {}, dict(records, manual_events=[False, 0]), dict(records, manual_events=[1, True]),
                    dict(records, scheduled_runs=[1, 14]), dict(records, pump_budget=[0, 1]),
                    dict(records, pump_budget=None), dict(records, scheduled_runs=[3, 2**32]),
                    dict(records, scheduled_runs=[2, 14]), dict(records, extra=[0, 0])):
            with self.subTest(bad=bad):
                self.assertEqual(capture(dict(status, pump_records=bad))[:2], (2, ""))
        self.assertEqual(self.run_check(dict(STATUS, pump_records=records))[:2], (2, ""))
        self.assertEqual(self.run_check(dict(status, equipment_storage_checks={"pump_budget": False}))[:2], (2, ""))
        self.assertEqual(self.run_check(STATUS, "--require-pump-records")[:2], (2, ""))

    def test_saved_local_records_are_checked_and_retained(self):
        for language in ("de", "en"):
            result, output, error = self.run_check(dict(STATUS, oled_language=language))
            self.assertEqual((result, error), (0, ""))
            self.assertEqual(json.loads(output).get("oled_language"), language)
        for invalid in (None, True, 1, "de-DE", "en ", {}, ["de"]):
            self.assertEqual(self.run_check(dict(STATUS, oled_language=invalid))[0], 2)
        records = {"profile_phase": [0, 0], "usage_meters": [2, 8], "sensor_offsets": [3, 9]}
        result, output, error = self.run_check(dict(STATUS, local_records=records))
        self.assertEqual((result, error), (0, ""))
        self.assertEqual(json.loads(output)["local_records"], records)
        modern = dict(STATUS, settings_checks={"sensor_profiles": True})
        extended = dict(records, sensor_profiles=[1, 27])
        result, output, error = self.run_check(dict(modern, local_records=extended))
        self.assertEqual((result, error), (0, ""))
        self.assertEqual(json.loads(output)["local_records"], extended)
        self.assertEqual(self.run_check(modern)[0], 2)
        for invalid in (records, dict(records, sensor_profiles=None), dict(records, sensor_profiles=[0, 9])):
            self.assertEqual(self.run_check(dict(modern, local_records=invalid))[0], 2)
        for invalid in (None, {}, dict(records, usage_meters=None), dict(records, sensor_offsets=[0, 9]),
                        dict(records, profile_phase=[False, 0]), dict(records, extra=[4, 5])):
            with self.subTest(invalid=invalid):
                self.assertEqual(self.run_check(dict(STATUS, local_records=invalid))[0], 2)
        self.assertNotIn("local_records", json.loads(self.run_check(STATUS)[1]))

    def test_running_partition_digest_is_independent_of_elf_and_version(self):
        label = b"\x1eGROVA-FOUNDER-S3:founder-dev.test\x00"
        original = ota_image(identity=label + b"old")
        selected = ota_image(identity=label + b"new")
        self.image.write_bytes(selected)
        args = ("--application", str(self.image))
        for bad in (original[-32:].hex(), hashlib.sha256(selected).hexdigest(), None, False, "0" * 64, "bad"):
            result, output, error = self.run_check({**STATUS, "firmware_image_sha256": bad}, *args)
            self.assertEqual((result, output), (2, ""))
            self.assertIn("running image", error)
        digest = selected[-32:].hex()
        result, output, error = self.run_check({**STATUS, "firmware_image_sha256": digest},
                                               *args, "--require-running-image")
        self.assertEqual((result, error), (0, ""))
        report = json.loads(output)
        self.assertEqual(report["application_sha256"], hashlib.sha256(selected).hexdigest())
        self.assertEqual(report["firmware_image_sha256"], digest)
        self.assertEqual(self.run_check(STATUS, *args, "--require-running-image")[0], 2)
        self.assertEqual(self.run_check(STATUS, "--require-running-image", expect_request=False)[0], 2)
        self.assertNotIn("firmware_image_sha256", json.loads(self.run_check(STATUS, *args)[1]))
        self.assertEqual(verify_postflight_image(self.image, report, require_running_image=True)
                         ["firmware_image_sha256"], digest)
        for bad in ({}, {"firmware_image_sha256": original[-32:].hex()}, {"firmware_image_sha256": None}):
            with self.assertRaisesRegex(ValueError, "running image"):
                verify_postflight_image(self.image, bad, require_running_image=True)

    def test_archived_postflight_rechecks_silicon_against_local_image(self):
        data = bytearray(ota_image())
        struct.pack_into("<BHH", data, 14, 0, 102, 203)
        data[-32:] = hashlib.sha256(data[:-32]).digest()
        self.image.write_bytes(data)
        for revision in (102, 203):
            report = verify_postflight_image(self.image, {"chip_revision": revision}, require_chip_revision=True)
            self.assertEqual(report["checked_chip_revision"], revision)
        for receipt in ({"chip_revision": 204, "checked_chip_revision": 204}, {"checked_chip_revision": 102},
                        {"chip_revision": 102, "checked_chip_revision": 103}, {"chip_revision": False},
                        {"chip_revision": None}, None):
            with self.subTest(receipt=receipt), self.assertRaises(ValueError):
                verify_postflight_image(self.image, receipt)
        self.assertNotIn("checked_chip_revision", verify_postflight_image(self.image, {}))
        with self.assertRaisesRegex(ValueError, "lacks an observed chip revision"):
            verify_postflight_image(self.image, {}, require_chip_revision=True)

    def test_application_matches_board_silicon_at_postflight(self):
        data = bytearray(ota_image())
        struct.pack_into("<BHH", data, 14, 0, 102, 203)
        data[-32:] = hashlib.sha256(data[:-32]).digest()
        self.image.write_bytes(data)
        for revision in (101, 102, 203, 204):
            result, output, error = self.run_check({**STATUS, "chip_revision": revision}, "--application", str(self.image))
            if 102 <= revision <= 203:
                self.assertEqual(result, 0, error)
                self.assertEqual(json.loads(output)["checked_chip_revision"], revision)
            else:
                self.assertEqual((result, output), (2, ""))
                self.assertIn("outside image range", error)
        result, output, error = self.run_check(STATUS, "--application", str(self.image))
        self.assertEqual(result, 0, error)
        self.assertNotIn("checked_chip_revision", json.loads(output))
        struct.pack_into("<BHH", data, 14, 0, 203, 102)
        data[-32:] = hashlib.sha256(data[:-32]).digest()
        self.image.write_bytes(data)
        result, output, error = self.run_check(STATUS, "--application", str(self.image), expect_request=False)
        self.assertEqual((result, output), (2, ""))
        self.assertIn("Inverted", error)

    def test_dashboard_layout_receipt_and_postflight_comparison(self):
        layout = {"version": 1, "revision": 3, "layout": {
            "hidden": ["climate.temperature_c"], "wide": [], "order": ["light.lux"], "sourceCards": [],
            "sources": [["climate.temperature_c", "SHT4x@ch3/0x44"]],
        }}
        result, output, error = self.run_check(STATUS, "--dashboard-layout", dashboard=layout)
        self.assertEqual((result, error), (0, ""))
        receipt = json.loads(output)
        self.assertEqual(receipt["dashboard_layout_revision"], 3)
        digest = receipt["dashboard_layout_sha256"]
        self.assertNotIn("SHT4x", output)
        result, _, error = self.run_check(
            STATUS, "--expect-dashboard-layout-sha256", digest.upper(), dashboard=layout)
        self.assertEqual((result, error), (0, ""))
        for changed in ({**layout, "revision": 4}, {**layout, "layout": {**layout["layout"], "hidden": []}}):
            result, output, error = self.run_check(
                STATUS, "--expect-dashboard-layout-sha256", digest, dashboard=changed, expect_followup=False)
            self.assertEqual((result, output), (2, ""))
            self.assertIn("Dashboard layout SHA-256 does not match", error)
        result, output, error = self.run_check(
            STATUS, "--dashboard-layout", dashboard=layout,
            after_status={**STATUS, "boot_session_id": "0123456789abcdef"})
        self.assertEqual((result, output), (2, ""))
        self.assertIn("changed while reading the exports", error)

    def test_checks_new_ota_failure_within_the_preflight_boot(self):
        boot = "0123456789abcdef"
        failed = {**STATUS, "boot_session_id": boot, "ota_last_error": "RECEIVE", "ota_failure_count": 3}
        options = ("--expect-boot-session", boot, "--expect-ota-error", "RECEIVE",
                   "--after-ota-failure-count", "2")
        result, output, error = self.run_check(failed, *options)
        self.assertEqual((result, error), (0, ""))
        receipt = json.loads(output)
        self.assertEqual(receipt["ota_failure_count"], 3)
        self.assertEqual(receipt["ota_last_error"], "RECEIVE")
        flag = "--require-partial-ota-transfer"
        field = "ota_last_failed_transfer"
        partial = {"written_bytes": 1460, "total_bytes": 4096}
        code, out, err = self.run_check({**failed, field: {**partial, "extra": "omit"}}, *options, flag)
        self.assertEqual(code, 0, err)
        self.assertEqual(json.loads(out)[field], partial)
        for invalid in (None, {**partial, "written_bytes": True}, {**partial, "written_bytes": 0},
                        {**partial, "written_bytes": 4096}, {**partial, "written_bytes": 4097}):
            self.assertEqual(self.run_check({**failed, field: invalid}, *options, flag)[0], 2)
        for changed, expected in (
            ({"ota_failure_count": 2}, "failure count did not increase"),
            ({"ota_failure_count": None}, "failure count did not increase"),
            ({"ota_failure_count": True}, "failure count did not increase"),
            ({"ota_last_error": "END"}, "error does not match"),
            ({"boot_session_id": "abcdef0123456789"}, "Boot session ID does not match"),
        ):
            with self.subTest(changed=changed):
                result, output, error = self.run_check({**failed, **changed}, *options)
                self.assertEqual((result, output), (2, ""))
                self.assertIn(expected, error)
        result, _, error = self.run_check(failed, "--after-ota-failure-count", "2", expect_request=False)
        self.assertEqual(result, 2)
        self.assertIn("requires --expect-boot-session", error)

    def test_failure_evidence_must_agree_even_without_interruption_options(self):
        # Before .244 a valid phase could be reported without a counter.
        for fields in ({}, {"ota_last_error": "BEGIN"}, {"ota_failure_count": 0},
                       {"ota_last_error": "UNKNOWN", "ota_failure_count": 2**32 - 1}):
            code, output, error = self.run_check({**STATUS, **fields})
            self.assertEqual(code, 0, error)
            receipt = json.loads(output)
            for key, value in fields.items():
                self.assertEqual(receipt[key], value)
        for fields in ({"ota_failure_count": 0, "ota_last_error": "RECEIVE"},
                       {"ota_failure_count": 1}, {"ota_last_error": "BAD"},
                       {"ota_last_error": None}, {"ota_failure_count": True},
                       {"ota_failure_count": -1}, {"ota_failure_count": 2**32},
                       {"ota_failure_count": None}, {"ota_last_failed_transfer": None}):
            with self.subTest(fields=fields):
                code, output, error = self.run_check({**STATUS, **fields})
                self.assertEqual((code, output), (2, ""))
                self.assertIn("OTA", error)

    def test_local_ota_refusals_never_claim_payload_progress(self):
        for reason in ("PAUSE", "TARGET"):
            status = {**STATUS, "ota_last_error": reason, "ota_failure_count": 1}
            code, out, err = self.run_check(status)
            self.assertEqual(code, 0, err)
            self.assertEqual(json.loads(out)["ota_last_error"], reason)
            status["ota_last_failed_transfer"] = {"written_bytes": 0, "total_bytes": 1024}
            self.assertEqual(self.run_check(status)[0], 2)

    def test_local_image_refusal_has_no_or_complete_progress(self):
        status = {**STATUS, "ota_last_error": "IMAGE", "ota_failure_count": 2}
        self.assertEqual(self.run_check(status, "--expect-ota-error", "IMAGE")[0], 0)
        for written in (0, 500, 1024, 1025):
            status["ota_last_failed_transfer"] = {"written_bytes": written, "total_bytes": 1024}
            code, out, err = self.run_check(status)
            self.assertEqual(code, 0 if written == 1024 else 2, err)
            if not code:
                self.assertEqual(json.loads(out)["ota_last_failed_transfer"]["written_bytes"], written)

    def test_connect_error_precedes_payload_writes(self):
        status = {**STATUS, "ota_last_error": "CONNECT", "ota_failure_count": 1}
        self.assertEqual(self.run_check(status)[0], 0)
        for written in (0, 1, 1024):
            status["ota_last_failed_transfer"] = {"written_bytes": written, "total_bytes": 1024}
            code, out, err = self.run_check(status)
            self.assertEqual(code, 2 if written else 0, err)
            if written:
                self.assertEqual(out, "")
            else:
                self.assertEqual(json.loads(out)["ota_last_failed_transfer"]["written_bytes"], 0)

    def test_partial_transfer_size_matches_local_candidate(self):
        data = ota_image(elf=bytes.fromhex("ab" * 32))
        self.image.write_bytes(data)
        boot = "0123456789abcdef"
        partial = {"written_bytes": 12, "total_bytes": len(data)}
        status = {**STATUS, "boot_session_id": boot, "ota_last_error": "RECEIVE", "ota_failure_count": 3,
                  "ota_last_failed_transfer": partial}
        args = ("--failed-transfer-image", str(self.image), "--expect-boot-session", boot, "--after-ota-failure-count", "2")
        code, out, err = self.run_check(status, *args)
        self.assertEqual(code, 0, err)
        report = json.loads(out)
        self.assertEqual(report["size_matched_local_candidate"]["application_sha256"], hashlib.sha256(data).hexdigest())
        self.assertEqual(report["firmware_elf_sha256"], STATUS["firmware_elf_sha256"])
        for override in ({"ota_last_error": "CONNECT"}, {"ota_failure_count": 4},
                         {"ota_last_failed_transfer": {**partial, "written_bytes": len(data)}},
                         {"ota_last_failed_transfer": {**partial, "total_bytes": len(data) + 1}}):
            self.assertEqual(self.run_check(dict(status, **override), *args)[0], 2)
        self.assertEqual(self.run_check(dict(status, ota_failure_count=2**32-1), *args[:-1], str(2**32-2))[0], 2)
        self.image.write_bytes(b"incomplete")
        self.assertEqual(self.run_check(status, *args, expect_request=False)[0], 2)

    def test_partial_transfer_checks_candidate_silicon_independently(self):
        run, prior, post, candidate = self.partial_transfer_files()
        data = bytearray(candidate.read_bytes())
        struct.pack_into("<BHH", data, 14, 0, 102, 203)
        data[-32:] = hashlib.sha256(data[:-32]).digest()
        candidate.write_bytes(data)
        metadata = verify_ota_image(candidate)
        boot = prior["boot_session_id"]
        args = ("--failed-transfer-image", str(candidate), "--expect-boot-session", boot,
                "--after-ota-failure-count", str(prior["ota_failure_count"]))
        for revision in (101, 102, 203, 204):
            status = dict(STATUS, chip_revision=revision, boot_session_id=boot, ota_last_error="RECEIVE",
                          ota_failure_count=post["ota_failure_count"], ota_last_failed_transfer=post["ota_last_failed_transfer"])
            code, out, error = self.run_check(status, *args)
            offline = run(dict(prior, chip_revision=revision),
                          dict(post, chip_revision=revision, size_matched_local_candidate=metadata),
                          "--require-chip-revision")
            with self.subTest(revision=revision):
                if 102 <= revision <= 203:
                    self.assertEqual(code, 0, error)
                    self.assertEqual(offline.returncode, 0, offline.stderr)
                    self.assertEqual(json.loads(offline.stdout)["candidate_checked_chip_revision"], revision)
                else:
                    self.assertEqual((code, out), (2, ""))
                    self.assertEqual((offline.returncode, offline.stdout), (1, ""))
                    for message in (error, offline.stderr):
                        self.assertIn("outside image range", message)

    def test_saved_candidate_reader_requires_a_version_and_literal_true(self):
        run, prior, post, candidate = self.partial_transfer_files()
        candidate.write_bytes(ota_image(identity=b"\x1eGROVA-FOUNDER-S3:v1.1.0\x00GROVA-PLAN:3\x00"))
        local = verify_ota_image(candidate)
        progress = dict(post["ota_last_failed_transfer"], total_bytes=local["application_bytes"])
        saved = dict(post, ota_last_failed_transfer=progress, size_matched_local_candidate=local)
        ok = run(prior, saved)
        self.assertEqual(ok.returncode, 0, ok.stderr)
        self.assertIs(json.loads(ok.stdout)["size_matched_local_candidate"]["supports_plan_ledger_v3"], True)
        for value in (1, 1.0):
            bad = dict(saved, size_matched_local_candidate=dict(local, supports_plan_ledger_v3=value))
            rejected = run(prior, bad)
            self.assertEqual((rejected.returncode, rejected.stdout), (1, ""))
        for bad in (dict(local, firmware_version=None), dict(local, firmware_version="invalid version"),
                    {k: v for k, v in local.items() if k != "firmware_version"},
                    dict(local, supports_plan_ledger_v3=False)):
            with self.subTest(bad=bad), self.assertRaisesRegex(ValueError, "candidate"):
                check_ota.preflight_evidence(dict(saved, size_matched_local_candidate=bad))

    def test_archived_partial_transfer_must_support_the_candidate_size_match(self):
        self.image.write_bytes(ota_image(elf=bytes.fromhex("ab" * 32)))
        candidate = verify_ota_image(self.image)
        size = candidate["application_bytes"]
        partial = dict(written_bytes=12, total_bytes=size)
        receipt = dict(hardware_profile=STATUS["hardware_profile"], ota_ready=True, paused=True,
                       all_outputs_off=True, ota_failure_count=3, ota_last_error="RECEIVE",
                       ota_last_failed_transfer=partial, size_matched_local_candidate=candidate)
        check_ota.preflight_evidence(receipt)
        oversized = check_ota.FOUNDER_OTA_SLOT_BYTES + 1
        for change in (dict(ota_last_failed_transfer=dict(partial, total_bytes=size + 1)),
                       dict(ota_last_failed_transfer=dict(partial, total_bytes=oversized),
                            size_matched_local_candidate=dict(candidate, application_bytes=oversized)),
                       dict(ota_last_failed_transfer=dict(partial, written_bytes=0)),
                       dict(ota_last_failed_transfer=dict(partial, written_bytes=size)),
                       dict(ota_failure_count=2**32 - 1), dict(size_matched_local_candidate=None),
                       dict(size_matched_local_candidate=dict(candidate, application_bytes=float(size))),
                       dict(size_matched_local_candidate=dict(candidate, application_sha256=None)),
                       dict(size_matched_local_candidate=dict(candidate, firmware_elf_sha256="0"*64))):
            with self.subTest(change=change), self.assertRaisesRegex(ValueError, "candidate"):
                check_ota.preflight_evidence({**receipt, **change})
        del receipt["ota_last_failed_transfer"]
        with self.assertRaisesRegex(ValueError, "candidate"):
            check_ota.preflight_evidence(receipt)

    def test_signed_partial_transfer_binds_receiver_pin_and_trailer(self):
        from select_ota_release import check_recovery_application, check_reinstall
        pin = "9a" * 32
        run, prior, post, candidate = self.partial_transfer_files(pin)
        app = verify_ota_image(candidate)
        self.assertEqual(post["ota_last_failed_transfer"]["total_bytes"], app["application_bytes"] + 64)
        result = run(prior, post)
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertEqual(json.loads(result.stdout)["ota_publisher_ed25519"], pin)
        self.assertEqual(check_recovery_application(self.image, prior, None)["ota_publisher_ed25519"], pin)
        check_reinstall(dict(app, transition="upgrade"), prior, None)
        for bad in (None, "0" * 64, pin.upper(), "ab" * 32):
            with self.subTest(bad=bad):
                changed = dict(prior, ota_publisher_ed25519=bad)
                with self.assertRaisesRegex(ValueError, "publisher"):
                    check_recovery_application(self.image, changed, None)
                with self.assertRaisesRegex(ValueError, "publisher"):
                    check_reinstall(dict(app, transition="upgrade"), changed, None)
                self.assertEqual(run(changed, post).returncode, 1)
        unpinned = {k: v for k, v in app.items() if k != "ota_publisher_ed25519"}
        with self.assertRaisesRegex(ValueError, "publisher"):
            check_reinstall(dict(unpinned, transition="upgrade"), prior, None)
        for change in (dict(ota_last_failed_transfer=dict(written_bytes=12, total_bytes=app["application_bytes"])),
                       dict(size_matched_local_candidate=unpinned),
                       dict(ota_publisher_ed25519="12" * 32)):
            with self.subTest(change=change):
                self.assertEqual(run(prior, {**post, **change}).returncode, 1)
        too_large = dict(app, application_bytes=check_ota.FOUNDER_OTA_SLOT_BYTES - 63)
        with self.assertRaisesRegex(ValueError, "slot"):
            check_reinstall(dict(too_large, transition="upgrade"), prior, None)

    def test_signed_handoff_includes_signature_in_slot_limit(self):
        from firmware_image import FOUNDER_OTA_SLOT_BYTES, OTA_SIGNATURE_BYTES
        from verify_soak_update import failed_boot_evidence, verify_handoff

        pin = "9a" * 32
        _, prior, _, candidate = self.partial_transfer_files(pin)
        manifest, *_ = bundles.read_verified_backup(self.image.parent / "backup.zip")
        prior.update(chip_revision=0, checked_chip_revision=0, schedule_resume_pending=False,
                     schedule_run_enabled=False, pause_save_failed=False)
        identity = b"\x1eGROVA-FOUNDER-S3:v1.1.0\0GROVA-PLAN:3\0GROVA-OTA:1:" + pin.encode() + b"\0"
        base = len(ota_image(identity=identity))

        def write_candidate(room):
            data = ota_image(identity=identity + bytes(FOUNDER_OTA_SLOT_BYTES - room - base))
            self.assertEqual(len(data), FOUNDER_OTA_SLOT_BYTES - room)
            candidate.write_bytes(data)
            post = dict(prior, boot_session_id="02"*8, firmware_version="v1.1.0",
                        application_sha256=hashlib.sha256(data).hexdigest(), firmware_image_sha256=data[-32:].hex(),
                        firmware_ota=dict(running_slot="ota_1", state="valid", acceptance="accepted"))
            return post

        def handoff(post):
            image = verify_postflight_image(candidate, post, require_chip_revision=True, require_running_image=True)
            return verify_handoff(manifest, prior, post, image, BOARD, "ota_1")

        def rejected_boot(post):
            status = dict(STATUS, **post)
            status.update(firmware_ota=dict(running_slot="ota_1", state="pending_verify", acceptance="safety_failed"),
                          outputs=[dict(row, voltage_setpoint=0) for row in STATUS["outputs"]],
                          ota_ready=False, healthy=False, warning="OTA_BOOT", active_faults=["OTA_BOOT"])
            failed = candidate.with_suffix(".json")
            failed.write_text(json.dumps(status))
            recovery = dict(prior, boot_session_id="03"*8, preflight_boot_session_id=prior["boot_session_id"],
                            running_slot="ota_0")
            return failed_boot_evidence(recovery, failed, candidate)

        fits = write_candidate(OTA_SIGNATURE_BYTES)
        self.assertEqual(handoff(fits)["outcome"], "new_boot_accepted")
        self.assertEqual(rejected_boot(fits)["acceptance"], "safety_failed")
        over = write_candidate(OTA_SIGNATURE_BYTES - 16)
        for check in (handoff, rejected_boot):
            with self.subTest(check=check.__name__), self.assertRaisesRegex(ValueError, "slot"):
                check(over)

    def partial_transfer_files(self, pin=None):
        folder = self.image.parent
        archive, before, after = folder / "backup.zip", folder / "before.json", folder / "after.json"
        capability = b"GROVA-PLAN:3\0GROVA-OTA:1:" + pin.encode("ascii") + b"\0" if pin else b""
        self.image.write_bytes(ota_image(identity=b"\x1eGROVA-FOUNDER-S3:v1.0.0\x00" + capability))
        candidate = folder / "candidate.bin"
        candidate.write_bytes(ota_image(identity=b"\x1eGROVA-FOUNDER-S3:v1.1.0\x00" + capability))
        status = dict(STATUS, firmware_version="v1.0.0", boot_session_id="01"*8,
                      firmware_image_sha256=self.image.read_bytes()[-32:].hex(),
                      firmware_ota=dict(running_slot="ota_0", state="valid"),
                      healthy=True, settings_ok=True, ota_failure_count=1, ota_last_error="RECEIVE",
                      virtual_sensors=dict(settings_ok=True, revision=4),
                      outputs=[dict(row, voltage_setpoint=0) for row in STATUS["outputs"]])
        if pin:
            status["ota_publisher_ed25519"] = pin
        equipment = dict(format="grova-core-equipment", version=1, hardware_profile=STATUS["hardware_profile"],
                         firmware_version=status["firmware_version"], configuration=dict(revision=0, equipment=[], fan_ports=[]))
        virtual = dict(format="grova-virtual-climate", controller=BOARD.removeprefix("grova-core-"),
                       version=1, next_id=1, items=[])
        options = ("--require-valid-slot", "--require-healthy", "--require-zero-analog-setpoints",
                   "--application", str(self.image), "--require-running-image")
        exports = dict(equipment=equipment, virtual=virtual, dashboard=dict(version=1, revision=0, layout=None))
        code, output, error = self.run_check(status, *options, "--configuration-backup", str(archive), **exports)
        self.assertEqual(code, 0, error)
        prior = json.loads(output)
        local = verify_ota_image(candidate)
        progress = dict(written_bytes=12, total_bytes=local["application_bytes"] + (64 if pin else 0))
        failed = dict(status, ota_failure_count=2, ota_last_failed_transfer=progress)
        code, output, error = self.run_check(failed, *options, "--equipment", "--virtual-sensors", "--dashboard-layout",
            "--failed-transfer-image", str(candidate), "--expect-boot-session", prior["boot_session_id"],
            "--after-ota-failure-count", str(prior["ota_failure_count"]), **exports)
        self.assertEqual(code, 0, error)
        post = json.loads(output)
        command = [sys.executable, Path(check_ota.__file__).with_name("verify_soak_update.py"), archive, after,
                   self.image, "--board-id", BOARD, "--expect-slot", "ota_0", "--require-running-image",
                   "--failed-transfer-image", candidate]

        def run(first, last, *options):
            before.write_text(json.dumps(first))
            after.write_text(json.dumps(last))
            return subprocess.run([*command, "--capture-receipt", before, *options], capture_output=True, text=True)

        return run, prior, post, candidate

    def test_interrupted_transfer_and_recovery_use_one_baseline(self):
        _, prior, failure, candidate = self.partial_transfer_files()
        folder = self.image.parent
        before, failed, after = (folder / name for name in ("before.json", "failed.json", "recovered.json"))
        base = [sys.executable, Path(check_ota.__file__).with_name("verify_soak_update.py"),
                folder / "backup.zip", after, self.image, "--board-id", BOARD, "--expect-slot", "ota_0",
                "--capture-receipt", before, "--interrupted-transfer", failed, candidate]

        def counters(starts):
            usage = {port: dict(starts=0, on_ms=0) for port in check_ota.FOUNDER_OUTPUT_IDS}
            usage["FAN1"] = dict(starts=starts, on_ms=100 * starts)
            return dict(output_command_usage=usage,
                        timed_digital_cutoff=dict(deadline_count=0, last_lag_us=0, max_lag_us=0))

        evidence = dict(chip_revision=0, checked_chip_revision=0, schedule_resume_pending=False,
                        schedule_run_enabled=False, pause_save_failed=False, idle_counters=counters(1))
        prior.update(evidence)
        failure.update(evidence)
        recovered = dict(prior, boot_session_id="03"*8, idle_counters=counters(0), ota_failure_count=0)
        del recovered["ota_last_error"]

        def check(first, middle, last):
            for path, data in zip((before, failed, after), (first, middle, last)):
                path.write_text(json.dumps(data))
            return subprocess.run([*base, "--verify-recovery"], capture_output=True, text=True)

        result = check(prior, failure, recovered)
        self.assertEqual(result.returncode, 0, result.stderr)
        report = json.loads(result.stdout)
        self.assertEqual(report["outcome"], "previous_image_running")
        self.assertTrue(report["new_boot_counters_zero"])
        transfer = report["interrupted_transfer"]
        self.assertEqual(transfer["outcome"], "partial_transfer_size_matched")
        self.assertEqual(transfer["boot_session_id"], prior["boot_session_id"])
        self.assertTrue(transfer["idle_counters_unchanged"])
        self.assertEqual(transfer["size_matched_local_candidate"], verify_ota_image(candidate))
        self.assertNotIn("rollback", report)

        for flags in ([], ["--require-handoff"], ["--verify-recovery", "--failed-boot", failed, candidate]):
            misuse = subprocess.run([*base, *flags], capture_output=True, text=True)
            self.assertEqual((misuse.returncode, misuse.stdout), (2, ""), misuse.stderr)

        def no_counters(row):
            return {k: v for k, v in row.items() if k != "idle_counters"}

        cases = [(no_counters(prior), no_counters(failure), recovered),
                 (prior, failure, no_counters(recovered)),
                 (prior, failure, dict(recovered, idle_counters=counters(1))),
                 (prior, failure, dict(recovered, ota_failure_count=1, ota_last_error="RECEIVE")),
                 (prior, failure, dict(recovered, boot_session_id=prior["boot_session_id"])),
                 (prior, {k: v for k, v in failure.items() if k != "pause_save_failed"}, recovered),
                 (prior, {k: v for k, v in failure.items() if k != "checked_chip_revision"}, recovered)]
        for change in (dict(boot_session_id=recovered["boot_session_id"]), dict(cube_id="grova-core-112233445566"),
                       dict(ota_failure_count=3), dict(equipment_revision=1), dict(idle_counters=counters(2)),
                       dict(firmware_image_sha256="ab"*32), dict(chip_revision=1, checked_chip_revision=1),
                       dict(chip_revision=1), dict(schedule_run_enabled=True)):
            cases.append((prior, dict(failure, **change), recovered))
        for index, records in enumerate(cases):
            with self.subTest(case=index):
                result = check(*records)
                self.assertEqual((result.returncode, result.stdout), (1, ""), result.stderr)
                self.assertNotIn("Traceback", result.stderr)
        candidate.write_bytes(self.image.read_bytes())
        substituted = check(prior, failure, recovered)
        self.assertEqual((substituted.returncode, substituted.stdout), (1, ""))
        self.assertIn("candidate", substituted.stderr)

    def test_idle_since_boot_uses_postflight_totals_and_requires_a_different_boot(self):
        # Reuse the verified original archive and application without a transfer.
        _, prior, _, _ = self.partial_transfer_files()
        folder = self.image.parent
        after = folder / "reconnect.json"
        cmd = [sys.executable, Path(check_ota.__file__).with_name("verify_soak_update.py"), folder / "backup.zip",
               after, self.image, "--board-id", BOARD, "--expect-slot", "ota_0", "--require-idle-since-boot"]
        def check(post, *flags):
            after.write_text(json.dumps(post))
            return subprocess.run([*cmd, *flags], capture_output=True, text=True)

        usage = {name: dict(starts=0, on_ms=0) for name in check_ota.FOUNDER_OUTPUT_IDS}
        counters = dict(output_command_usage=usage,
                        timed_digital_cutoff=dict(deadline_count=0, last_lag_us=0, max_lag_us=0))
        post = dict(prior, boot_session_id="03"*8, idle_counters=counters, ota_failure_count=0,
                    firmware_ota=dict(running_slot="ota_0", state="valid", acceptance="accepted"))
        del post["ota_last_error"]
        result = check(post)
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertTrue(json.loads(result.stdout)["new_boot_counters_zero"])
        for bad in (dict(post, boot_session_id=prior["boot_session_id"]),
                    {k: v for k, v in post.items() if k != "idle_counters"},
                    dict(post, idle_counters=dict(counters, output_command_usage=dict(usage, OUT5_1=dict(starts=1, on_ms=0)))),
                    dict(post, idle_counters=dict(counters, output_command_usage=dict(usage, FAN2=dict(starts=0, on_ms=1)))),
                    dict(post, idle_counters=dict(counters, output_command_usage=dict(usage, OUT12_2=None)))):
            result = check(bad)
            self.assertEqual((result.returncode, result.stdout), (1, ""), result.stderr)
        self.assertEqual(check(post, "--failed-transfer-image", self.image, "--capture-receipt", after).returncode, 2)

    def test_require_idle_counters_rejects_two_missing_snapshots(self):
        run, prior, post, _ = self.partial_transfer_files()
        flag = "--require-idle-counters"
        missing = run(prior, post, flag)
        self.assertEqual((missing.returncode, missing.stdout), (1, ""))
        self.assertIn("Missing paired idle counters", missing.stderr)
        usage = {name: dict(starts=3, on_ms=25) for name in check_ota.FOUNDER_OUTPUT_IDS}
        counters = dict(output_command_usage=usage,
                        timed_digital_cutoff=dict(deadline_count=0, last_lag_us=0, max_lag_us=0))
        first, last = (dict(item, idle_counters=counters) for item in (prior, post))
        ok = run(first, last, flag)
        self.assertEqual(ok.returncode, 0, ok.stderr)
        self.assertTrue(json.loads(ok.stdout)["idle_counters_unchanged"])
        changed = dict(counters, output_command_usage=dict(usage, OUT5_1=dict(starts=4, on_ms=25)))
        for sample in (post, dict(post, idle_counters=changed)):
            rejected = run(first, sample, flag)
            self.assertEqual((rejected.returncode, rejected.stdout), (1, ""))

    def test_offline_partial_transfer_matches_one_new_failure_and_the_local_candidate(self):
        run, prior, post, candidate = self.partial_transfer_files()
        local = verify_ota_image(candidate)
        accepted = dict(running_slot="ota_0", state="valid", acceptance="accepted")
        for slot, phase in ((prior["firmware_ota"], "RECEIVE"), (accepted, "END")):
            result = run(dict(prior, firmware_ota=slot), dict(post, firmware_ota=slot, ota_last_error=phase))
            self.assertEqual(result.returncode, 0, result.stderr)
            report = json.loads(result.stdout)
            self.assertEqual(report["outcome"], "partial_transfer_size_matched")
            self.assertEqual(report["size_matched_local_candidate"], local)
            self.assertFalse(report["boot_changed"] or report["slot_changed"])
            self.assertNotIn("recording_args", report)
        records = dict(profile_phase=[0, 0], usage_meters=[1, 7], sensor_offsets=[0, 0])
        item = dict(output="OUT5_1", state="saved", starts=1, saved_starts=1, on_ms=180, saved_on_ms=180)
        def observed(sample, **change):
            meters = dict(settings_ok=True, revision=1, items=[dict(item, **change)])
            phase = dict(settings_ok=True, revision=0, count=0)
            return dict(sample, local_records=records, local_progress=dict(profile_phase=phase, usage_meters=meters))
        pinned = observed(prior)
        for first, last in ((pinned, observed(post, on_ms=181, saved_on_ms=181)),
                            (pinned, observed(post, on_ms=181)),
                            (pinned, dict(post, local_records=records)),
                            (dict(prior, local_records=records), observed(post))):
            result = run(first, last)
            self.assertEqual((result.returncode, result.stdout), (1, ""), result.stderr)
            self.assertNotIn("Traceback", result.stderr)
        result = run(pinned, observed(post))
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertTrue(json.loads(result.stdout)["local_progress_unchanged"])
        for first, last in ((post, post), (prior, dict(post, ota_failure_count=3)),
                            (prior, dict(post, boot_session_id="02"*8)), (prior, dict(post, firmware_ota=accepted)),
                            (prior, dict(post, firmware_ota=dict(prior["firmware_ota"], running_slot="ota_1"))),
                            (prior, dict(post, ota_last_error="CONNECT")), (prior, dict(post, equipment_revision=1)),
                            (dict(prior, paused=False), post), (dict(prior, healthy=False), post),
                            (dict(prior, application_sha256="ab"*32), post),
                            ({k: v for k, v in prior.items() if k != "firmware_image_sha256"}, post),
                            (prior, {k: v for k, v in post.items() if k != "size_matched_local_candidate"}),
                            ({k: v for k, v in prior.items() if k != "ota_failure_count"}, post)):
            result = run(first, last)
            self.assertEqual((result.returncode, result.stdout), (1, ""), result.stderr)
            self.assertNotIn("Traceback", result.stderr)
        for flag in ("--require-new-boot", "--require-slot-change"):
            self.assertEqual(run(prior, post, flag).returncode, 2)
        candidate.write_bytes(self.image.read_bytes())
        self.assertEqual(candidate.stat().st_size, post["ota_last_failed_transfer"]["total_bytes"])
        substituted = run(prior, post)
        self.assertEqual((substituted.returncode, substituted.stdout), (1, ""))
        self.assertIn("candidate", substituted.stderr)

    def test_dashboard_layout_accepts_unset_and_rejects_invalid_records(self):
        unset = {"version": 1, "revision": 0, "layout": None}
        result, output, error = self.run_check(STATUS, "--dashboard-layout", dashboard=unset)
        self.assertEqual((result, error), (0, ""))
        self.assertEqual(json.loads(output)["dashboard_layout_revision"], 0)
        for record in ({**unset, "version": True}, {**unset, "revision": 2}, {**unset, "layout": {}},
                       {**unset, "other_scope": "configuration"}):
            with self.subTest(record=record):
                result, output, error = self.run_check(
                    STATUS, "--dashboard-layout", dashboard=record, expect_followup=False)
                self.assertEqual((result, output), (2, ""))
                self.assertIn("dashboard layout", error)

    def test_dashboard_receipt_matches_firmware_identifier_and_list_limits(self):
        empty = dict(hidden=[], wide=[], order=[], sourceCards=[], sources=[])
        for key, limit in (("hidden", 64), ("wide", 512), ("order", 512), ("sourceCards", 512), ("sources", 64)):
            item = ["source", "a" * 80] if key == "sources" else "a"
            record = {"version": 1, "revision": 1, "layout": {**empty, key: [item] * limit}}
            self.assertEqual(len(check_ota.dashboard_layout_digest(record)), 64)
            record["layout"][key].append(item)
            with self.subTest(key=key), self.assertRaisesRegex(ValueError, "dashboard layout"):
                check_ota.dashboard_layout_digest(record)
        for key, value in (("hidden", [""]), ("wide", ["a" * 101]), ("order", ["bad space"]),
                           ("sourceCards", ["Ã©"]), ("sources", [["id", "a" * 81]])):
            with self.subTest(key=key), self.assertRaisesRegex(ValueError, "dashboard layout"):
                check_ota.dashboard_layout_digest({"version": 1, "revision": 1, "layout": {**empty, key: value}})
        allowed = ["aA09._-@/|" * 10]
        check_ota.dashboard_layout_digest({"version": 1, "revision": 2, "layout": {**empty, "order": allowed}})

    def test_rejects_oversized_truncated_and_delayed_status_bodies(self):
        for headers, now, error in (
            ({"Content-Length": str(check_ota.STATUS_MAX_BODY + 1)}, [0], "Status exceeds 1024 KiB"),
            ({"Content-Length": "3"}, [0, 1, 2], "body_length"),
            ({}, [0, 10], "body_deadline"),
        ):
            with (self.subTest(headers=headers, now=now),
                  patch.object(check_ota, "HTTPConnection") as connection,
                  patch.object(check_ota.time, "monotonic", side_effect=now)):
                response = io.BytesIO(b"{}")
                response.status = 200
                response.headers = headers
                connection.return_value.getresponse.return_value = response
                with self.assertRaisesRegex(ValueError, error):
                    check_ota.get_status("http://controller.test")
                connection.return_value.close.assert_called_once()

    def test_conflicting_status_and_export_fields_cannot_issue_a_receipt(self):
        status = b'{"ota_ready":false,' + json.dumps(STATUS).encode("utf-8")[1:]
        for args, options in (
            ((status,), {}),
            ((STATUS, "--equipment"), {"equipment": b'{"configuration":{"revision":1,"revision":0}}',
                                       "expect_followup": False}),
        ):
            with self.subTest(options=options):
                result, output, error = self.run_check(*args, **options)
                self.assertNotEqual(result, 0)
                self.assertEqual(output, "")
                self.assertIn("Duplicate field", error)

    def test_accepts_ready_paused_board_and_prints_allowed_fields(self):
        result, stdout, stderr = self.run_check(STATUS)
        self.assertEqual(result, 0, stderr)
        self.assertEqual(json.loads(stdout), {
            "cube_id": BOARD, "hardware_profile": "grova_founder_s3",
            "firmware_build_env": "grova_founder_s3",
            "firmware_version": "founder-dev.test", "firmware_elf_sha256": ELF_SHA256,
            "equipment_revision": 0, "ota_ready": True, "paused": True, "all_outputs_off": True,
        })

    def test_checks_build_after_ota_even_when_version_is_unchanged(self):
        result, _, stderr = self.run_check(STATUS, "--expect-elf-sha256", ELF_SHA256.upper())
        self.assertEqual(result, 0, stderr)
        result, stdout, stderr = self.run_check(STATUS, "--expect-elf-sha256", "b2" * 32)
        self.assertEqual(result, 2)
        self.assertEqual(stdout, "")
        self.assertIn("Firmware ELF SHA-256 does not match", stderr)

    def test_receipt_preserves_valid_chip_revision(self):
        for value in (0, 103):
            result, stdout, stderr = self.run_check({**STATUS, "chip_revision": value})
            self.assertEqual(result, 0, stderr)
            self.assertEqual(json.loads(stdout)["chip_revision"], value)
        for invalid in (True, "103", 65535):
            result, _, stderr = self.run_check({**STATUS, "chip_revision": invalid})
            self.assertEqual(result, 2)
            self.assertIn("chip revision", stderr)

    def test_preflight_accepts_older_status_without_elf_fingerprint(self):
        status = {key: value for key, value in STATUS.items() if key != "firmware_elf_sha256"}
        result, stdout, stderr = self.run_check(status)
        self.assertEqual(result, 0, stderr)
        self.assertIsNone(json.loads(stdout)["firmware_elf_sha256"])
        result, _, stderr = self.run_check(status, "--expect-elf-sha256", ELF_SHA256)
        self.assertEqual(result, 2)
        self.assertIn("Firmware ELF SHA-256 does not match", stderr)

    def test_rejects_unsafe_or_unknown_status(self):
        for changes, message in (
            ({"cube_id": "other"}, "Board ID"),
            ({"hardware_profile": "grova_core_v1"}, "Founder S3"),
            ({"firmware_build_env": "grova_founder_s3_bringup"}, "Founder S3"),
            ({"firmware_build_env": None}, "Founder S3"),
            ({"ota_ready": 1}, "ready for OTA"),
            ({"rest_mode": {"enabled": False}}, "Pause"),
            ({"outputs": [{"percent": 0}] * 4}, "seven reported zero outputs"),
            ({"outputs": [STATUS["outputs"][0], *STATUS["outputs"][:-1]]}, "seven reported zero outputs"),
            ({"fan2": {"current_pct": 25}}, "seven reported zero outputs"),
            ({"equipment_revision": False}, "Equipment revision"),
            ({"equipment_revision": 1}, "Equipment revision"),
            ({"firmware_elf_sha256": "a1"}, "Invalid firmware ELF SHA-256"),
            ({"firmware_elf_sha256": "0" * 64}, "Invalid firmware ELF SHA-256"),
        ):
            with self.subTest(changes=changes):
                result, stdout, stderr = self.run_check({**STATUS, **changes})
                self.assertEqual(result, 2)
                self.assertEqual(stdout, "")
                self.assertIn(message, stderr)

    def test_zero_elf_expectation_rejected_before_status_request(self):
        result, output, error = self.run_check(STATUS, "--expect-elf-sha256", "0" * 64, expect_request=False)
        self.assertEqual((result, output), (2, ""))
        self.assertIn("--expect-elf-sha256", error)

    def test_matches_verified_application_image_to_running_build(self):
        data = ota_image()
        self.image.write_bytes(data)
        result, stdout, stderr = self.run_check(STATUS, "--application", str(self.image))
        self.assertEqual(result, 0, stderr)
        self.assertEqual(json.loads(stdout).get("firmware_build_env"), STATUS["firmware_build_env"])
        self.assertEqual(json.loads(stdout)["application_sha256"], hashlib.sha256(data).hexdigest())
        self.assertEqual(verify_ota_image(self.image)["application_bytes"], len(data))

        different = {**STATUS, "firmware_elf_sha256": "b2" * 32}
        result, stdout, stderr = self.run_check(different, "--application", str(self.image))
        self.assertEqual(result, 2)
        self.assertEqual(stdout, "")
        self.assertIn("Firmware ELF SHA-256 does not match", stderr)

    def test_rejects_invalid_application_before_contacting_board(self):
        image = ota_image()
        overrun = bytearray(image)
        struct.pack_into("<I", overrun, 28, 0xffffffff)
        bad_checksum = image[:-33] + bytes([image[-33] ^ 1])
        for data, error in (
            (b"", "Invalid ESP32 image header"),
            (ota_image(chip_id=0), "chip ID"),
            (ota_image(descriptor_magic=0), "application descriptor"),
            (ota_image(elf=bytes(32)), "ELF fingerprint unavailable"),
            (overrun, "segment extends"),
            (bad_checksum + hashlib.sha256(bad_checksum).digest(), "image checksum"),
            (image[:-1] + bytes([image[-1] ^ 1]), "image SHA-256"),
            (image + b"\xff", "footer length"),
        ):
            with self.subTest(error=error):
                self.image.write_bytes(data)
                result, stdout, stderr = self.run_check(
                    STATUS, "--application", str(self.image), expect_request=False)
                self.assertEqual(result, 2)
                self.assertEqual(stdout, "")
                self.assertIn(error, stderr)

    def test_image_requires_disjoint_segments_and_a_loaded_code_entry(self):
        def check(address, entry, first=0x3c000020):
            image = bytearray(ota_image())
            struct.pack_into("<I", image, 4, entry)
            struct.pack_into("<I", image, 24, first)
            struct.pack_into("<I", image, 24 + 8 + 256, address)
            image[-32:] = hashlib.sha256(image[:-32]).digest()
            self.image.write_bytes(image)
            return verify_ota_image(self.image)

        check(0x40378000, 0x40378000)
        check(0x40378100, 0x40378100, first=0x40378000)
        for address, entry, error in (
                (0x3c00011c, 0x3c00011c, "overlap"),
                (0xfffffffe, 0x40378000, "range"),
                (0, 0x40378000, "padding"),
                (0x40378000, 0x40378004, "entry"),
                (0x40378000, 0x3c000020, "entry"),
                (0x40378000, 0, "entry"),
                (0x40378000, 0x40377ffc, "entry")):
            with self.subTest(address=address, entry=entry), self.assertRaisesRegex(ValueError, error):
                check(address, entry)

    def test_s3_load_regions_and_shared_instruction_data_ram(self):
        def check(first, code=0x40378000):
            data = bytearray(ota_image()[:-32])
            struct.pack_into("<I", data, 24, first)
            struct.pack_into("<I", data, 4, code)
            struct.pack_into("<I", data, 24 + 8 + 256, code)
            self.image.write_bytes(data + hashlib.sha256(data).digest())
            return verify_ota_image(self.image)

        # The 256-byte data payload can abut the code through either alias.
        for address in (0x3fc88004, 0x3fcfff00, 0x50001f00, 0x600fff00):
            check(address)
        check(0x3fc88000, 0x40378100)
        for address in (0x1000, 0x40000000, 0x3fcfff04, 0x50001f04, 0x600fff04):
            with self.subTest(address=address), self.assertRaisesRegex(ValueError, "load range"):
                check(address)
        for code in (0x40378000, 0x403780fc):
            with self.subTest(code=code), self.assertRaisesRegex(ValueError, "overlap"):
                check(0x3fc88000, code)

    def test_flash_mapped_segments_match_their_file_page_offsets(self):
        def check(drom, irom):
            data = bytearray(ota_image()[:-32])
            struct.pack_into("<I", data, 4, irom)
            struct.pack_into("<I", data, 24, drom)
            struct.pack_into("<I", data, 24 + 8 + 256, irom)
            self.image.write_bytes(data + hashlib.sha256(data).digest())
            return verify_ota_image(self.image)

        # Payloads start at file offsets 0x20 and 0x128. Header edits
        # preserve the payload XOR and the outer SHA-256 is recomputed.
        self.assertEqual(check(0x3c010020, 0x42020128)["firmware_elf_sha256"], ELF_SHA256)
        for drom, irom in ((0x3c010024, 0x42020128), (0x3c010020, 0x42020124),
                           (0x3bfffffc, 0x42020128), (0x3dfffffc, 0x42020128)):
            with self.subTest(drom=drom, irom=irom), self.assertRaisesRegex(ValueError, "flash mapping"):
                check(drom, irom)

    def test_distinct_payloads_cannot_claim_one_s3_flash_page(self):
        def check(region, gap, page, extra=0):
            raw = ota_image(identity=bytes(extra))
            data = bytearray(raw[:24 + 8 + 256 + extra + 8 + 4])
            if region == 0x42000000:
                struct.pack_into("<I", data, 4, region + 0x128)
                struct.pack_into("<I", data, 24 + 8 + 256 + extra, region + 0x128)
            if gap:
                data[1] += 1
                data.extend(struct.pack("<II", 0, gap - 8) + bytes(gap - 8))
            # Preserve the intra-page offset. A zero payload leaves the XOR intact.
            data[1] += 1
            data.extend(struct.pack("<II", region + page * 65536 + 0x134, 4) + bytes(4))
            data = data.ljust(len(data) | 15, b"\x00") + raw[-33:-32]
            self.image.write_bytes(data + hashlib.sha256(data).digest())
            verify_ota_image(self.image)

        for region in (0x3c000000, 0x42000000):
            check(region, 65536, 1)
            for gap in (0, 65536):
                with self.subTest(region=region, gap=gap), self.assertRaisesRegex(ValueError, "flash page"):
                    check(region, gap, 0)
        # The first DROM payload starts on page zero and ends on page one.
        with self.assertRaisesRegex(ValueError, "flash page"):
            check(0x3c000000, 65536, 1, extra=65536)

    def test_nonzero_ota_checksum_padding_fails_with_matching_digest(self):
        data = bytearray(ota_image()[:-32])
        end = 24 + 8 + 256 + 8 + 4
        self.assertGreater(len(data) - 1, end)
        for offset in (end, len(data) - 2):
            bad = data.copy()
            bad[offset] = 0xff
            self.image.write_bytes(bad + hashlib.sha256(bad).digest())
            with self.subTest(offset=offset), self.assertRaisesRegex(ValueError, "OTA checksum padding"):
                verify_ota_image(self.image)

    def test_alignment_segments_do_not_occupy_load_addresses(self):
        raw = ota_image()
        data = bytearray(raw[:24 + 8 + 256 + 8 + 4])
        data[1] += 2
        data.extend((struct.pack("<II", 0, 4) + bytes(4)) * 2)
        data = data.ljust(len(data) | 15, b"\x00") + raw[-33:-32]
        self.image.write_bytes(data + hashlib.sha256(data).digest())
        self.assertEqual(verify_ota_image(self.image)["firmware_elf_sha256"], ELF_SHA256)

    def test_rejects_unaligned_second_segment_even_with_correct_checksum_and_digest(self):
        data = bytearray(ota_image()[:-32])
        # Extend the four-byte code segment into the zero-filled footer padding.
        # XOR is unchanged, and the digest covers the new length.
        struct.pack_into("<I", data, 24 + 8 + 256 + 4, 5)
        self.image.write_bytes(data + hashlib.sha256(data).digest())
        with self.assertRaisesRegex(ValueError, "OTA segment length"):
            verify_ota_image(self.image)

    def test_rejects_application_larger_than_ota_partition(self):
        with self.image.open("wb") as image:
            image.truncate(0x640001)
        with self.assertRaisesRegex(ValueError, "OTA slot capacity"):
            verify_ota_image(self.image)

    def test_records_and_compares_equipment_content(self):
        configuration = {
            "revision": 0, "schema": 5,
            "equipment": [{"name": "do-not-print"}], "fan_ports": [],
        }
        backup = {"format": "grova-core-equipment", "version": 1,
                  "hardware_profile": "grova_founder_s3", "firmware_version": STATUS["firmware_version"],
                  "configuration": configuration, "created_at_s": 100}
        result, stdout, stderr = self.run_check(STATUS, "--equipment", equipment=backup)
        self.assertEqual(result, 0, stderr)
        self.assertNotIn("do-not-print", stdout)
        digest = json.loads(stdout)["equipment_sha256"]
        records = {"profile_phase": [1, 7], "usage_meters": [2, 8], "sensor_offsets": [3, 9]}
        before = dict(STATUS, local_records=records)
        after = dict(STATUS, local_records=dict(records, usage_meters=[2, 9]))
        result, stdout, stderr = self.run_check(before, "--equipment", equipment=backup, after_status=after)
        self.assertEqual((result, stdout), (2, ""))
        self.assertIn("changed while reading", stderr)
        result, stdout, stderr = self.run_check(
            dict(STATUS, oled_language="de"), "--equipment", equipment=backup, after_status=dict(STATUS, oled_language="en"))
        self.assertEqual((result, stdout), (2, ""))
        self.assertIn("changed while reading", stderr)
        after_status = {**STATUS, "firmware_version": "founder-dev.new"}
        after_backup = {**backup, "firmware_version": "founder-dev.new", "created_at_s": 300,
                        "configuration": dict(reversed(list(configuration.items())))}
        result, stdout, stderr = self.run_check(
            after_status, "--expect-equipment-sha256", digest.upper(), equipment=after_backup)
        self.assertEqual(result, 0, stderr)
        self.assertEqual(json.loads(stdout)["equipment_sha256"], digest)

        changed = {**after_backup, "configuration": {**configuration, "equipment": []}}
        result, stdout, stderr = self.run_check(
            after_status, "--expect-equipment-sha256", digest, equipment=changed, expect_followup=False)
        self.assertEqual(result, 2)
        self.assertEqual(stdout, "")
        self.assertIn("Equipment configuration SHA-256 does not match", stderr)

    def test_verifies_restored_content_across_revisions(self):
        configuration = {"schema": 5, "fan_ports": [], "equipment": []}
        backup = {"format": "grova-core-equipment", "version": 1, "hardware_profile": "grova_founder_s3",
                  "firmware_version": STATUS["firmware_version"], "configuration": {**configuration, "revision": 0}}
        code, stdout, stderr = self.run_check(STATUS, "--equipment", equipment=backup)
        self.assertEqual(code, 0, stderr)
        receipt = json.loads(stdout)
        args = ["--revision", "2", "--expect-equipment-content-sha256", receipt["equipment_content_sha256"]]
        new_status = {**STATUS, "equipment_revision": 2}
        updated = {**backup, "configuration": {**configuration, "revision": 2}}
        code, stdout, stderr = self.run_check(new_status, *args, equipment=updated)
        self.assertEqual(code, 0, stderr)
        self.assertNotEqual(json.loads(stdout)["equipment_sha256"], receipt["equipment_sha256"])
        for export, error in ((backup, "revision does not match"),
                              ({**updated, "configuration": {**updated["configuration"], "schema": 6}},
                               "content SHA-256 does not match")):
            code, stdout, stderr = self.run_check(new_status, *args, equipment=export, expect_followup=False)
            self.assertEqual(code, 2)
            self.assertEqual(stdout, "")
            self.assertIn(error, stderr)

    def test_optional_analog_check_requires_two_zero_setpoints_around_the_export(self):
        outputs = [{**port, "voltage_setpoint": 0} if port["id"].startswith("0_10V") else port
                   for port in STATUS["outputs"]]
        status = {**STATUS, "outputs": outputs}
        backup = {"format": "grova-core-equipment", "version": 1, "hardware_profile": "grova_founder_s3",
                  "firmware_version": STATUS["firmware_version"],
                  "configuration": {"schema": 5, "revision": 0, "fan_ports": [], "equipment": []}}
        options = ["--require-zero-analog-setpoints", "--equipment"]
        code, stdout, stderr = self.run_check(status, *options, equipment=backup)
        self.assertEqual(code, 0, stderr)
        self.assertEqual(json.loads(stdout)["analog_setpoints_v"], {"0_10V_OUT_1": 0, "0_10V_OUT_2": 0})
        for value in (None, True, 0.1):
            changed = [{**port, "voltage_setpoint": value} if port["id"] == "0_10V_OUT_1" else port
                       for port in outputs]
            code, stdout, stderr = self.run_check(status, *options, equipment=backup, after_status={**status, "outputs": changed})
            self.assertEqual(code, 2)
            self.assertEqual(stdout, "")
            self.assertIn("zero setpoints for both analog outputs", stderr)

    def test_rejects_stale_or_invalid_equipment_export(self):
        configuration = {"revision": 0, "schema": 5, "equipment": [], "fan_ports": []}
        backup = {"format": "grova-core-equipment", "version": 1,
                  "hardware_profile": "grova_founder_s3", "firmware_version": STATUS["firmware_version"],
                  "configuration": configuration}
        for changed, error in (
            ({"configuration": {**configuration, "revision": 1}}, "revision does not match"),
            ({"configuration": {**configuration, "revision": False}}, "revision does not match"),
            ({"firmware_version": "old"}, "reported Founder build"),
            ({"version": True}, "reported Founder build"),
            ({"configuration": {}}, "no valid configuration payload"),
            ({"configuration": {**configuration, "equipment": ["x" * 16384]}}, "exceeds 16 KiB"),
        ):
            with self.subTest(error=error):
                result, stdout, stderr = self.run_check(
                    STATUS, "--equipment", equipment={**backup, **changed}, expect_followup=False)
                self.assertEqual(result, 2)
                self.assertEqual(stdout, "")
                self.assertIn(error, stderr)

    def test_pins_ota_boot_session(self):
        current = "1234567890abcdef"
        status = {**STATUS, "boot_session_id": current}
        result, stdout, stderr = self.run_check(status, "--expect-boot-session", current)
        self.assertEqual(result, 0, stderr)
        self.assertEqual(json.loads(stdout)["boot_session_id"], current)
        for observed, message in (
            (STATUS, "Boot session ID does not match"),
            ({**status, "boot_session_id": "fedcba0987654321"}, "Boot session ID does not match"),
            ({**status, "boot_session_id": None}, "Invalid boot session ID"),
        ):
            with self.subTest(observed=observed):
                result, stdout, stderr = self.run_check(observed, "--expect-boot-session", current)
                self.assertEqual((result, stdout), (2, ""))
                self.assertIn(message, stderr)
        result, stdout, stderr = self.run_check(status, "--expect-boot-session", "XYZ", expect_request=False)
        self.assertEqual((result, stdout), (2, ""))
        self.assertIn("16 lowercase hexadecimal digits", stderr)

    def test_requires_new_boot_and_healthy_status_when_requested(self):
        previous = "1234567890abcdef"
        current = "fedcba0987654321"
        healthy = {**STATUS, "healthy": True, "settings_ok": True}
        ready = {**healthy, "boot_session_id": current}
        options = ("--previous-boot-session", previous, "--require-healthy")
        result, stdout, stderr = self.run_check(ready, *options)
        self.assertEqual(result, 0, stderr)
        report = json.loads(stdout)
        self.assertEqual(report["boot_session_id"], current)
        self.assertIs(report["healthy"], True)
        self.assertIs(report["settings_ok"], True)
        for status, message in (
            (healthy, "unavailable to prove a new boot"),
            ({**ready, "boot_session_id": previous}, "still in the preflight boot session"),
            ({**ready, "healthy": 1}, "healthy operation and valid settings"),
            ({**ready, "settings_ok": False}, "healthy operation and valid settings"),
        ):
            with self.subTest(status=status):
                result, stdout, stderr = self.run_check(status, *options)
                self.assertEqual((result, stdout), (2, ""))
                self.assertIn(message, stderr)
        result, stdout, stderr = self.run_check(
            ready, "--previous-boot-session", "invalid", expect_request=False)
        self.assertEqual((result, stdout), (2, ""))
        self.assertIn("16 lowercase hexadecimal digits", stderr)

    def test_pause_must_not_hide_a_pending_release_or_failed_save(self):
        flags = dict(schedule_resume_pending=False, schedule_run_enabled=False, pause_save_failed=False)
        status = {**STATUS, **flags}
        rc, stdout, _ = self.run_check(status)
        self.assertEqual(rc, 0)
        receipt = json.loads(stdout)
        self.assertEqual({key: receipt[key] for key in flags}, flags)
        legacy = json.loads(self.run_check(STATUS)[1])
        self.assertFalse(flags.keys() & legacy.keys())
        backup = {"format": "grova-core-equipment", "version": 1,
                  "hardware_profile": "grova_founder_s3", "firmware_version": STATUS["firmware_version"],
                  "configuration": {"revision": 0, "equipment": [], "fan_ports": []}}
        result, stdout, stderr = self.run_check(status, "--equipment", equipment=backup, after_status=STATUS)
        self.assertEqual((result, stdout), (2, ""))
        self.assertIn("changed", stderr)
        for field in flags:
            for value in (True, 0, None, "false"):
                with self.subTest(field=field, value=value):
                    changed = {**status, field: value}
                    for result, stdout, stderr in (
                        self.run_check(changed),
                        self.run_check(status, "--equipment", equipment=backup, after_status=changed),
                    ):
                        self.assertEqual((result, stdout), (2, ""))
                        self.assertIn(field, stderr)

        # Pre-.406 firmware could report a bad Rest byte with no failed-save flag.
        checks = {"pause": True, "application": True, "clock": False}
        valid = dict(status, settings_checks=checks)
        self.assertEqual(self.run_check(valid)[0], 0)
        for bad in (None, [], {"pause": False}, {"application": False}, {"pause": 1}, {"application": 1}):
            changed = dict(status, settings_checks=bad)
            with self.subTest(settings_checks=bad):
                for result, stdout, stderr in (
                    self.run_check(changed),
                    self.run_check(valid, "--equipment", equipment=backup, after_status=changed),
                ):
                    self.assertEqual((result, stdout), (2, ""))
                    self.assertIn("settings_checks", stderr)

    def test_health_requires_consistent_storage(self):
        status = dict(STATUS, healthy=True, settings_ok=True, boot_session_id="12" * 8,
                      optional_settings_checks={"targets": False})
        backup = {"format": "grova-core-equipment", "version": 1,
                  "hardware_profile": "grova_founder_s3", "firmware_version": STATUS["firmware_version"],
                  "configuration": {"revision": 0, "equipment": [], "fan_ports": []}}
        for key in ("equipment", "clock", "fan", "wifi"):
            with self.subTest(key=key):
                bad = dict(status, settings_checks={key: False})
                self.assertEqual(self.run_check(bad)[0], 0)
                for result, stdout, stderr in (
                    self.run_check(bad, "--require-healthy"),
                    self.run_check(status, "--equipment", "--require-healthy", equipment=backup, after_status=bad),
                ):
                    self.assertEqual((result, stdout), (2, ""))
                    self.assertIn("settings_checks." + key, stderr)
        self.assertEqual(self.run_check(status, "--require-healthy")[0], 0)
        optional = dict(status, equipment_storage_checks={"storage": True, "pump_budget": False})
        self.assertEqual(self.run_check(optional, "--require-healthy")[0], 0)
        for details in (None, [], {"storage": False}, {"configuration": False},
                        {"manual_events": 1}, {"scheduled_runs": False}):
            bad = dict(status, equipment_storage_checks=details)
            with self.subTest(details=details):
                self.assertEqual(self.run_check(bad)[0], 0)
                for result, stdout, stderr in (
                    self.run_check(bad, "--require-healthy"),
                    self.run_check(status, "--equipment", "--require-healthy", equipment=backup, after_status=bad),
                ):
                    self.assertEqual((result, stdout), (2, ""))
                    self.assertIn("equipment_storage_checks", stderr)

    def test_accepted_boot_rejects_conflicting_equipment_health(self):
        status = dict(STATUS, healthy=True, settings_ok=True, settings_checks={"equipment": True},
                      equipment_settings_ok=True, boot_session_id="22" * 8,
                      firmware_ota={"running_slot": "ota_1", "state": "valid", "acceptance": "accepted"})
        backup = {"format": "grova-core-equipment", "version": 1,
                  "hardware_profile": status["hardware_profile"], "firmware_version": status["firmware_version"],
                  "configuration": {"revision": 0, "equipment": [], "fan_ports": []}}
        options = ("--previous-boot-session", "11" * 8, "--expect-elf-sha256", ELF_SHA256,
                   "--expect-slot", "ota_1", "--require-accepted", "--require-healthy")
        self.assertEqual(self.run_check(status, *options, "--equipment", equipment=backup)[0], 0)
        bad = dict(status, equipment_settings_ok=False)
        for phase, result in (
            ("before export", self.run_check(bad, *options)),
            ("after export", self.run_check(status, *options, "--equipment", equipment=backup, after_status=bad)),
        ):
            with self.subTest(phase=phase):
                code, stdout, stderr = result
                self.assertEqual((code, stdout), (2, ""))
                self.assertIn("equipment_settings_ok", stderr)

    def test_equipment_receipt_requires_same_paused_controller_on_both_sides(self):
        status = {**STATUS, "boot_session_id": "1234567890abcdef", "healthy": True,
                  "settings_ok": True, "firmware_ota": {"running_slot": "ota_1"}}
        backup = {"format": "grova-core-equipment", "version": 1,
                  "hardware_profile": "grova_founder_s3", "firmware_version": STATUS["firmware_version"],
                  "configuration": {"revision": 0, "equipment": [], "fan_ports": []}}
        for changes, message in (
            ({"boot_session_id": "fedcba0987654321"}, "boot session changed"),
            ({"firmware_ota": {"running_slot": "ota_0"}}, "boot session changed"),
            ({"firmware_elf_sha256": "b2" * 32}, "boot session changed"),
            ({"equipment_revision": 1}, "Equipment revision does not match"),
            ({"rest_mode": {"enabled": False}}, "Pause"),
            ({"healthy": False}, "healthy operation and valid settings"),
        ):
            with self.subTest(changes=changes):
                result, stdout, stderr = self.run_check(
                    status, "--equipment", "--require-healthy",
                    equipment=backup, after_status={**status, **changes})
                self.assertEqual((result, stdout), (2, ""))
                self.assertIn(message, stderr)

    def test_bundle_preflight_checks_current_revisions_and_pins_boot(self):
        status = {**STATUS, "boot_session_id": "1234567890abcdef", "equipment_revision": 9,
                  "virtual_sensors": {"revision": 4}}
        manifest = {"cube_id": BOARD}
        equipment = {"configuration": {"equipment": [], "fan_ports": []}}
        registry = {"private": "sensor"}
        source = (manifest, equipment, registry, None)
        origin = "http://controller.test"
        def preview(scope, revision):
            return {"valid": True, "expected_revision": revision, "scope": scope,
                    "boot_session_id": status["boot_session_id"]}
        def response(doc):
            stream = io.BytesIO(json.dumps(doc).encode())
            stream.status, stream.headers = 200, {}
            return stream
        status.update(chip_revision=1, firmware_ota={"running_slot": "ota_0"})
        cases = ((status, {}, {}, None),
                 ({**status, "chip_revision": 2}, {}, {}, "changed"),
                 ({**status, "chip_revision": True}, {}, {}, "revision"),
                 ({**status, "firmware_ota": {"running_slot": "ota_1"}}, {}, {}, "changed"),
                 ({**status, "firmware_build_env": "grova_core_v1"}, {}, {}, "firmware_build_env"),
                 ({**status, "firmware_version": "other"}, {}, {}, "changed"),
                 ({**status, "firmware_elf_sha256": "bb" * 32}, {}, {}, "changed"),
                 ({k: v for k, v in status.items() if k != "firmware_elf_sha256"}, {}, {}, "changed"),
                 ({**status, "equipment_revision": 10}, {}, {}, "changed"),
                 ({**status, "boot_session_id": "fedcba9876543210"}, {}, {}, "changed"),
                 (status, {"scope": "equipment"}, {}, "virtual_sensors"),
                 (status, {}, {"expected_revision": True}, "equipment"),
                 (status, {}, {"boot_session_id": "fedcba9876543210"}, "equipment"))
        for last, sensor_change, device_change, error in cases:
            with (self.subTest(error=error), patch.object(preflight, "read_verified_backup", return_value=source),
                  patch.object(check_ota, "HTTPConnection") as connection):
                client = connection.return_value
                client.getresponse.side_effect = [response(doc) for doc in
                    (status, {**preview("virtual_sensors", 4), **sensor_change},
                     {**preview("equipment", 9), **device_change}, last)]
                if error:
                    with self.assertRaisesRegex(ValueError, error):
                        preflight.preview_configuration(None, origin)
                else:
                    report = preflight.preview_configuration(None, origin)
                    self.assertEqual(report["archive_dashboard"], "unset")
                    self.assertNotIn("private", json.dumps(report))
                    headers = {"Content-Type": "application/json", "Origin": origin}
                    posts = [call("POST", check_ota.RESTORE_PREVIEW_PATH,
                                  json.dumps({"expected_revision": rev, "backup": backup},
                                             separators=(",", ":")).encode(), headers)
                             for rev, backup in ((4, registry), (9, equipment))]
                    self.assertEqual(client.request.call_args_list,
                                     [call("GET", check_ota.STATUS_PATH), *posts, call("GET", check_ota.STATUS_PATH)])
        with (patch.object(preflight, "read_verified_backup", return_value=source),
              patch.object(preflight, "get_status", return_value={**status, "cube_id": "another-board"}),
              patch.object(preflight, "request_json") as post, self.assertRaisesRegex(ValueError, "same Founder")):
            preflight.preview_configuration(None, origin)
        post.assert_not_called()
        with patch.object(check_ota, "HTTPConnection") as connection, self.assertRaisesRegex(ValueError, "16 KiB"):
            check_ota.request_json(origin, check_ota.RESTORE_PREVIEW_PATH, preview={"x": "x" * 16384})
        connection.return_value.request.assert_not_called()

    def test_virtual_rule_preview_checks_only_bound_inputs_including_paired_sources(self):
        sensor = {**VIRTUAL_ITEM,
                  "margin": {"surface_temperature_source": "SHT4x@ch2/0x44", "surface_signal": "climate.temperature_c",
                             "dew_point_source_id": 2, "dew_point_signal": "climate.dew_point_c"},
                  "leaf_vpd": {"mode": "estimated", "offset_k": -2.5},
                  "co2_comparison": {"source": "SCD41@ch1/0x62", "reference_source": "SCD41@ch2/0x62"},
                  "comparison_reference_id": 2, "drying_potential": {"pressure_mode": "standard"}}
        pair = {**VIRTUAL_ITEM, "id": 2, "source": "virtual/001122AABBCC/2", "name": "reference"}
        registry = {"format": "grova-virtual-climate", "version": 6, "controller": BOARD.removeprefix("grova-core-"),
                    "next_id": 3, "items": [sensor, pair]}
        bundles.virtual_sensor_digest(registry, BOARD)
        leaf = {"leaf_vpd_kpa", "leaf_vpd_estimated_kpa"}
        drying = {"drying_potential_g_kg", "drying_potential_estimated_g_kg"}
        paired = drying | {"dew_point_margin_k", "temperature_difference_k", "humidity_difference_pp"}
        signals = leaf | paired | {"air_vpd_kpa", "dew_point_c", "absolute_humidity_g_m3",
                                   "wet_bulb_estimated_c", "co2_difference_ppm"}
        rules = [{"source": sensor["source"], "signal": f"climate.{signal}"} for signal in sorted(signals)]
        config = {"equipment": [{"automation": {"rules": rules[:5]}}],
                  "fan_ports": [{"automation": {"rules": rules[5:11]}},
                                {"automation": {"rules": [rules[0], rules[-1]]}}]}

        def check(expected, main=sensor, other=pair):
            installed = {**registry, "items": [other, main]}
            bundles.virtual_sensor_digest(installed, BOARD)
            missing, changed = preflight.virtual_rule_conflicts(preflight.virtual_rule_requirements(config),
                                                                registry, installed)
            self.assertEqual(missing, [])
            self.assertEqual(changed, [{"source": sensor["source"], "signal": f"climate.{signal}", "name": sensor["name"]}
                                       for signal in sorted(expected)])

        check(set(), {**sensor, "name": "new"}, {**pair, "name": "new reference", "leaf_vpd": sensor["leaf_vpd"]})
        for field in ("temperature_source", "humidity_source"):
            check(signals, {**sensor, field: "SHT4x@ch3/0x44"})
            check(paired, other={**pair, field: "SHT4x@ch3/0x44"})
        check(paired, other={**pair, "source": "virtual/000000000000000F/2", "token_low": 15})
        check(leaf, {**sensor, "leaf_vpd": {"mode": "estimated", "offset_k": -2.25}})
        check(drying, {key: value for key, value in sensor.items() if key != "drying_potential"})
        check({"dew_point_margin_k"}, {**sensor, "margin": {**sensor["margin"], "surface_temperature_source": "SHT4x@ch3/0x44"}})
        check({"co2_difference_ppm"}, {**sensor, "co2_comparison": {**sensor["co2_comparison"], "source": "SCD41@ch3/0x62"}})

    def test_archive_rule_preview_after_simulated_sensor_restore(self):
        archive = self.image.with_suffix(".zip")
        origin = "http://controller.test"
        boot = "1234567890abcdef"
        status = {**STATUS, "boot_session_id": boot, "virtual_sensors": {"settings_ok": True, "revision": 4}}
        registry = {"format": "grova-virtual-climate", "version": 1, "controller": BOARD.removeprefix("grova-core-"),
                    "next_id": 2, "items": [VIRTUAL_ITEM]}
        rule = {"source": VIRTUAL_ITEM["source"], "signal": "climate.air_vpd_kpa", "direction": "lower",
                "target": 1.5, "band": 1, "delay_s": 0}
        device = {"id": "dev1", "profile": "fan_0_10v", "output": "0_10V_OUT_1", "name": "Vent",
                  "mode": "automatic", "automation": {"fallback_percent": 25, "rules": [rule]}}
        configuration = {"revision": 0, "equipment": [device], "fan_ports": [
            {"enabled": False, "name": "Zuluft"}, {"enabled": False, "name": "Abluft"}]}
        equipment = {"format": "grova-core-equipment", "version": 1, "hardware_profile": STATUS["hardware_profile"],
                     "firmware_version": STATUS["firmware_version"], "configuration": configuration}
        code, _, error = self.run_check(status, "--configuration-backup", str(archive), virtual=registry,
                                        equipment=equipment, dashboard={"version": 1, "revision": 0, "layout": None})
        self.assertEqual(code, 0, error)
        original = archive.read_bytes()
        installed = {**registry, "items": [{**VIRTUAL_ITEM, "id": 2, "source": "virtual/001122AABBCC/2"}],
                     "next_id": 3}
        live = {**status, "rest_mode": {"enabled": False}, "equipment_revision": 7}

        def check(last, blocked):
            revision = live["virtual_sensors"]["revision"]
            scopes = [("virtual_sensors", revision, registry)]
            if not blocked:
                scopes.append(("equipment", live["equipment_revision"], equipment))
            replies = [dict(valid=True, scope=scope, expected_revision=rev, boot_session_id=live["boot_session_id"])
                       for scope, rev, _ in scopes]
            replies.insert(1, installed)
            with (patch.object(sys, "argv", ["preview_configuration.py", str(archive), origin]),
                  patch.object(sys, "stdout", new_callable=io.StringIO) as out,
                  patch.object(sys, "stderr", new_callable=io.StringIO) as err,
                  patch.object(preflight, "get_status", side_effect=[live, last]) as reads,
                  patch.object(preflight, "request_json", side_effect=replies) as requests):
                if blocked or last != live:
                    with self.assertRaises(SystemExit) as exit_status:
                        preflight.main()
                    self.assertEqual(exit_status.exception.code, 1)
                else:
                    preflight.main()
                self.assertEqual(reads.call_args_list, [call(origin)] * 2)
                expected = [call(origin, check_ota.RESTORE_PREVIEW_PATH, 1024,
                                 preview={"expected_revision": rev, "backup": backup}) for _, rev, backup in scopes]
                expected.insert(1, call(origin, check_ota.VIRTUAL_SENSORS_PATH, check_ota.BACKUP_MAX_BYTES))
                self.assertEqual(requests.call_args_list, expected)
                if last != live:
                    self.assertEqual(out.getvalue(), "")
                    self.assertIn("changed", err.getvalue())
                    return
                return json.loads(out.getvalue())

        blocked = check(live, True)
        self.assertTrue(blocked["archive_valid"])
        self.assertFalse(blocked["compatible"])
        self.assertEqual(blocked["controller_previews"]["equipment"], {
            "status": "blocked", "checked_revision": 7,
            "missing_virtual_sensors": [{"source": VIRTUAL_ITEM["source"], "name": VIRTUAL_ITEM["name"]}]})
        self.assertIn("Restore the virtual sensors first", blocked["next_step"])
        check({**live, "boot_session_id": "fedcba9876543210"}, True)
        installed = {**registry, "items": [{**VIRTUAL_ITEM, "temperature_source": "SHT4x@ch2/0x44"}]}
        changed = check(live, True)
        self.assertFalse(changed["compatible"])
        self.assertTrue(changed["archive_valid"])
        self.assertEqual(changed["controller_previews"]["equipment"], {
            "status": "blocked", "checked_revision": 7,
            "changed_virtual_sensors": [{"source": rule["source"], "name": VIRTUAL_ITEM["name"],
                                         "signal": rule["signal"]}]})
        self.assertIn("Review", changed["next_step"])
        self.assertNotIn("SHT4x", json.dumps(changed))
        installed = {**registry, "items": [{**VIRTUAL_ITEM, "name": "renamed"}]}
        self.assertTrue(check(live, False)["compatible"])
        installed = registry
        live = {**live, "boot_session_id": "fedcba9876543210", "virtual_sensors": {"settings_ok": True, "revision": 5}}
        check({**live, "virtual_sensors": {"revision": 6}}, False)
        after = check(live, False)
        self.assertTrue(after["compatible"])
        self.assertEqual(after["boot_session_id"], live["boot_session_id"])
        self.assertEqual(after["controller_previews"], {"virtual_sensors": {"validated_revision": 5},
                                                       "equipment": {"validated_revision": 7}})
        self.assertEqual(archive.read_bytes(), original)

        # One absent definition is archived, the other is shared by both fans.
        external = {**VIRTUAL_ITEM, "id": 3, "source": "virtual/001122AABBCC/3", "name": "external-zone"}
        for fan in configuration["fan_ports"]:
            fan.update(automation={"rules": [{**rule, "source": external["source"]}]})
        code, _, error = self.run_check(status, "--configuration-backup", str(archive), virtual=registry,
                                        equipment=equipment, dashboard={"version": 1, "revision": 0, "layout": None})
        self.assertEqual(code, 0, error)
        original = archive.read_bytes()
        installed = {**registry, "items": []}
        blocked = check(live, True)
        self.assertTrue(blocked["archive_valid"])
        self.assertFalse(blocked["compatible"])
        self.assertEqual(blocked["controller_previews"]["equipment"]["missing_virtual_sensors"], [
            {"source": VIRTUAL_ITEM["source"], "name": VIRTUAL_ITEM["name"]},
            {"source": external["source"], "name": None}])
        self.assertIn(external["source"], blocked["next_step"])
        self.assertNotIn(VIRTUAL_ITEM["source"], blocked["next_step"])
        installed = registry
        live = {**live, "equipment_revision": 8, "virtual_sensors": {"settings_ok": True, "revision": 6}}
        partial = check(live, True)
        self.assertTrue(partial["archive_valid"])
        self.assertFalse(partial["compatible"])
        self.assertEqual(partial["controller_previews"], {
            "virtual_sensors": {"validated_revision": 6},
            "equipment": {"status": "blocked", "checked_revision": 8,
                          "missing_virtual_sensors": [{"source": external["source"], "name": None}]}})
        self.assertIn(external["source"], partial["next_step"])
        check({**live, "equipment_revision": 9}, True)
        installed = {**registry, "next_id": 4, "items": [VIRTUAL_ITEM, external]}
        live = {**live, "virtual_sensors": {"settings_ok": True, "revision": 7}}
        recovered = check(live, False)
        self.assertTrue(recovered["compatible"])
        self.assertEqual(recovered["controller_previews"],
                         {"virtual_sensors": {"validated_revision": 7}, "equipment": {"validated_revision": 8}})
        self.assertEqual(archive.read_bytes(), original)

    def test_saved_dashboard_preflight_rechecks_layout_between_status_reads(self):
        origin = "http://controller.test"
        boot = "1234567890abcdef"
        status = {**STATUS, "boot_session_id": boot, "virtual_sensors": {"revision": 4}}
        cards = {key: [] for key in ("hidden", "wide", "order", "sources", "sourceCards")}
        current = {"version": 1, "revision": 7, "layout": cards}
        preview = lambda scope, rev: {"valid": True, "expected_revision": rev, "scope": scope, "boot_session_id": boot}
        for last in (current, {**current, "revision": 8}):
            equipment = {"configuration": {"equipment": [], "fan_ports": []}}
            with (patch.object(preflight, "read_verified_backup", return_value=({"cube_id": BOARD}, equipment, {}, cards)),
                  patch.object(preflight, "get_status", return_value=status),
                  patch.object(preflight, "request_json", side_effect=[current, preview("virtual_sensors", 4),
                               preview("equipment", 0), preview("dashboard_layout", 7), last]) as client):
                if current == last:
                    report = preflight.preview_configuration(None, origin)
                    self.assertEqual(report["controller_previews"]["dashboard_layout"], {"validated_revision": 7})
                else:
                    with self.assertRaisesRegex(ValueError, "dashboard changed"):
                        preflight.preview_configuration(None, origin)
                self.assertEqual(client.call_args_list[3].kwargs["preview"],
                                 {"expected_revision": 7, "backup": {"format": "grova-dashboard-layout",
                                                                     "version": 1, "layout": cards}})

    def test_schedule_timezone_preview_tracks_choices_and_current_setting(self):
        status = {**STATUS, "boot_session_id": "01"*8, "equipment_revision": 1, "virtual_sensors": {"revision": 2},
                  "schedule_timezones": ["UTC", "Asia/Tokyo"], "schedule_timezone": "UTC"}
        equipment = {"configuration": {"equipment": [], "fan_ports": []}}
        source = ({"cube_id": BOARD, "schedule_timezone": "Asia/Tokyo"}, equipment, {}, None)
        replies = [dict(valid=True, scope=scope, expected_revision=revision, boot_session_id=status["boot_session_id"])
                   for scope, revision in (("virtual_sensors", 2), ("equipment", 1))]
        for initial, last, reason in [(status, status, None),
                (status, {**status, "schedule_timezone": "Asia/Tokyo"}, "changed"),
                ({**status, "schedule_timezones": ["UTC"]}, status, "unavailable")]:
            with (self.subTest(reason=reason), patch.object(preflight, "read_verified_backup", return_value=source),
                  patch.object(preflight, "get_status", side_effect=[initial, last]),
                  patch.object(preflight, "request_json", side_effect=replies)):
                if reason:
                    with self.assertRaisesRegex(ValueError, reason):
                        preflight.preview_configuration(None, "http://fixture")
                else:
                    r = preflight.preview_configuration(None, "http://fixture")
                    self.assertEqual(r["schedule_timezone"], dict(current="UTC", archived="Asia/Tokyo", matches=False))

    def test_preview_checks_final_identity_before_climate_settings(self):
        targets = {"temperature_c": 24, "humidity_pct": 65}
        boot = "01" * 8
        status = {**STATUS, "boot_session_id": boot, "virtual_sensors": {"revision": 2},
                  "optional_settings_checks": {"targets": True}, "targets": targets}
        source = ({"cube_id": BOARD, "climate_targets": targets},
                  {"configuration": {"equipment": [], "fan_ports": []}}, {}, None)
        replies = [{"valid": True, "scope": scope, "expected_revision": rev, "boot_session_id": boot}
                   for scope, rev in (("virtual_sensors", 2), ("equipment", 0))]
        for last, message in ((None, "same Founder"), ({"cube_id": "another-board"}, "same Founder"),
                              ({**status, "boot_session_id": "02" * 8, "targets": {}}, "boot or configuration changed")):
            with (self.subTest(last=last), patch.object(sys, "argv", ["preview", "backup.zip", "http://fixture"]),
                  patch.object(sys, "stdout", new_callable=io.StringIO) as out,
                  patch.object(sys, "stderr", new_callable=io.StringIO) as err,
                  patch.object(preflight, "read_verified_backup", return_value=source),
                  patch.object(preflight, "get_status", side_effect=[status, last]),
                  patch.object(preflight, "request_json", side_effect=replies)):
                with self.assertRaises(SystemExit) as failure:
                    preflight.main()
                self.assertEqual(failure.exception.code, 1)
                self.assertEqual(out.getvalue(), "")
                self.assertIn(message, err.getvalue())

    def test_missing_fan_rule_sensor_roundtrip_over_loopback(self):
        boot = "ab" * 8
        registry = {"format": "grova-virtual-climate", "version": 1, "controller": BOARD.removeprefix("grova-core-"),
                    "next_id": 2, "items": [VIRTUAL_ITEM]}
        rule = {"source": VIRTUAL_ITEM["source"], "signal": "climate.air_vpd_kpa", "direction": "lower",
                "target": 1.5, "band": 1, "delay_s": 0}
        fans = [{"enabled": False, "name": "Unused"}, {"enabled": True, "name": "Vent", "mode": "automatic",
                "automation": {"fallback_percent": 25, "rules": [rule]}}]
        equipment = {"format": "grova-core-equipment", "version": 1, "hardware_profile": STATUS["hardware_profile"],
                     "firmware_version": STATUS["firmware_version"],
                     "configuration": {"revision": 0, "equipment": [], "fan_ports": fans}}
        status = {**STATUS, "boot_session_id": boot, "virtual_sensors": {"revision": 4, "settings_ok": True}}
        archive = self.image.with_suffix(".zip")
        code, _, error = self.run_check(status, "--configuration-backup", str(archive), equipment=equipment,
                                        virtual=registry, dashboard={"revision": 0, "version": 1, "layout": None})
        self.assertEqual(code, 0, error)
        original = archive.read_bytes()
        target_boot = "bc" * 8
        status = {**status, "boot_session_id": target_boot, "equipment_revision": 7, "rest_mode": {"enabled": False}}
        routes = {check_ota.STATUS_PATH: status, check_ota.VIRTUAL_SENSORS_PATH: {**registry, "items": []}}
        with endpoint(routes, target_boot) as (target, requests):
            args = [sys.executable, preflight.__file__, str(archive), target]
            changed = {**VIRTUAL_ITEM, "humidity_source": "SHT4x@ch3/0x44"}
            for revision, items in enumerate(([], [changed], [VIRTUAL_ITEM]), 4):
                recovered = items == registry["items"]
                routes[check_ota.VIRTUAL_SENSORS_PATH] = {**registry, "items": items}
                status["virtual_sensors"] = {"revision": revision, "settings_ok": True}
                result = subprocess.run(args, capture_output=True, text=True, timeout=15)
                self.assertEqual(result.returncode, 0 if recovered else 1, result.stderr)
                report = json.loads(result.stdout)
                self.assertTrue(report["archive_valid"])
                self.assertEqual((report["compatible"], report["boot_session_id"]), (recovered, target_boot))
                expected = [("GET", check_ota.STATUS_PATH), ("POST", check_ota.RESTORE_PREVIEW_PATH,
                            {"expected_revision": status["virtual_sensors"]["revision"], "backup": registry}),
                            ("GET", check_ota.VIRTUAL_SENSORS_PATH)]
                if recovered:
                    expected.append(("POST", check_ota.RESTORE_PREVIEW_PATH, {"expected_revision": 7, "backup": equipment}))
                elif items:
                    self.assertEqual(report["controller_previews"]["equipment"]["changed_virtual_sensors"],
                                     [{"source": rule["source"], "signal": rule["signal"], "name": VIRTUAL_ITEM["name"]}])
                else:
                    self.assertEqual(report["controller_previews"]["equipment"]["missing_virtual_sensors"],
                                     [{"source": VIRTUAL_ITEM["source"], "name": VIRTUAL_ITEM["name"]}])
                self.assertEqual(requests, [*expected, ("GET", check_ota.STATUS_PATH)])
                requests.clear()
        self.assertEqual(archive.read_bytes(), original)

    def test_timezone_archive_cli_roundtrip_on_separate_loopback_origins(self):
        boot = "1234567890abcdef"
        status = {**STATUS, "boot_session_id": boot, "schedule_timezone": "Asia/Tokyo",
                  "schedule_timezones": ["UTC", "Asia/Tokyo"], "virtual_sensors": {"settings_ok": True, "revision": 4}}
        equipment = {"format": "grova-core-equipment", "version": 1, "hardware_profile": STATUS["hardware_profile"],
                     "firmware_version": STATUS["firmware_version"],
                     "configuration": {"revision": 0, "equipment": [], "fan_ports": []}}
        virtual = {"format": "grova-virtual-climate", "version": 1, "controller": BOARD.removeprefix("grova-core-"),
                   "next_id": 1, "items": []}
        layout = {"version": 1, "revision": 0, "layout": None}

        def cli(script, *args):
            path = Path(check_ota.__file__).with_name(script)
            result = subprocess.run([sys.executable, str(path), *args], capture_output=True, text=True, timeout=15)
            self.assertEqual(result.returncode, 0, result.stderr)
            return json.loads(result.stdout)

        status_path = check_ota.STATUS_PATH
        capture_routes = {status_path: status, check_ota.EQUIPMENT_PATH: equipment,
                          check_ota.VIRTUAL_SENSORS_PATH: virtual, check_ota.DASHBOARD_LAYOUT_PATH: layout}
        target_status = {**status, "schedule_timezone": "UTC", "equipment_revision": 7}
        archive = self.image.with_name("timezone.zip")
        with endpoint(capture_routes, boot) as (source, reads), endpoint({status_path: target_status}, boot) as (target, previews):
            cli("check_ota.py", source, "--board-id", BOARD, "--revision", "0",
                "--configuration-backup", str(archive), "--schedule-timezone")
            manifest = cli("configuration_backup.py", str(archive))
            self.assertEqual((manifest["version"], manifest["schedule_timezone"]), (2, "Asia/Tokyo"))
            result = cli("preview_configuration.py", str(archive), target)
        self.assertEqual(result["schedule_timezone"], {"current": "UTC", "archived": "Asia/Tokyo", "matches": False})
        self.assertEqual(reads, [("GET", path) for path in [*capture_routes, status_path]])
        self.assertEqual(previews, [("GET", status_path),
                                    ("POST", check_ota.RESTORE_PREVIEW_PATH, {"expected_revision": 4, "backup": virtual}),
                                    ("POST", check_ota.RESTORE_PREVIEW_PATH, {"expected_revision": 7, "backup": equipment}),
                                    ("GET", status_path)])

        targets = {"temperature_c": 24.5, "humidity_pct": 0}
        current = {"temperature_c": 23, "humidity_pct": 65}
        capture_routes[status_path] = {**status, "targets": targets, "optional_settings_checks": {"targets": True}}
        target_status.update(targets=current, optional_settings_checks={"targets": True})
        for options in ([], ["--schedule-timezone"]):
            with endpoint(capture_routes, boot) as (source, reads), endpoint({status_path: target_status}, boot) as (target, previews):
                cli("check_ota.py", source, "--board-id", BOARD, "--revision", "0", "--configuration-backup",
                    str(archive), "--climate-targets", *options)
                manifest = cli("configuration_backup.py", str(archive))
                self.assertEqual((manifest["version"], manifest["climate_targets"]), (3, targets))
                self.assertEqual("schedule_timezone" in manifest, bool(options))
                report = cli("preview_configuration.py", str(archive), target)
                self.assertEqual(report["climate_targets"], dict(current=current, archived=targets, matches=False))
                self.assertEqual(len(reads), 5)
                self.assertEqual(len(previews), 4)
        with ZipFile(archive) as bundle:
            members = {name: bundle.read(name) for name in bundle.namelist()}
        manifest["climate_targets"]["humidity_pct"] = 1
        with ZipFile(archive, "w") as bundle:
            for name, data in members.items():
                bundle.writestr(name, json.dumps(manifest) if name == bundles.MANIFEST else data)
        with self.assertRaisesRegex(ValueError, "Climate target digest"):
            bundles.verify(archive)

        fixed = {"temperature_source": "SHT4x@ch0/0x44", "humidity_source": "SCD41@ch2/0x62"}
        for snapshot, mode in ((capture_routes[status_path], "fixed"), (target_status, "auto")):
            snapshot["virtual_climate"] = {"input_mode": mode, **fixed}
            snapshot["optional_settings_checks"]["climate_inputs"] = True
        for options in ([], ["--climate-targets"], ["--schedule-timezone"], ["--climate-targets", "--schedule-timezone"]):
            with endpoint(capture_routes, boot) as (source, reads), endpoint({status_path: target_status}, boot) as (target, previews):
                cli("check_ota.py", source, "--board-id", BOARD, "--revision", "0", "--configuration-backup",
                    str(archive), "--climate-inputs", *options)
                manifest = cli("configuration_backup.py", str(archive))
                self.assertEqual((manifest["version"], manifest["climate_inputs"]), (4, {"mode": "fixed", **fixed}))
                self.assertEqual("climate_targets" in manifest, "--climate-targets" in options)
                self.assertEqual("schedule_timezone" in manifest, "--schedule-timezone" in options)
                report = cli("preview_configuration.py", str(archive), target)
                self.assertEqual(report["climate_inputs"], dict(current={"mode": "auto"}, archived=manifest["climate_inputs"],
                                                               matches=False))
                self.assertEqual([method for method, *_ in reads], ["GET"] * 5)
                self.assertEqual([request[:2] for request in previews], [
                    ("GET", status_path), ("POST", check_ota.RESTORE_PREVIEW_PATH),
                    ("POST", check_ota.RESTORE_PREVIEW_PATH), ("GET", status_path)])
        with ZipFile(archive) as bundle:
            members = {name: bundle.read(name) for name in bundle.namelist()}
        manifest["climate_inputs"] = {"mode": "auto"}
        with ZipFile(archive, "w") as bundle:
            for name, data in members.items():
                bundle.writestr(name, json.dumps(manifest) if name == bundles.MANIFEST else data)
        with self.assertRaisesRegex(ValueError, "Climate input digest"):
            bundles.verify(archive)

        binding = {"id": "lux", "signal": "light.lux"}
        capture_routes[status_path]["mqtt"] = {"inputs_ok": True, "host": "private", "inputs": [
            {**binding, "source": "mqtt/lux", "value": 300, "quality": "valid"}]}
        target_status["mqtt"] = {"inputs_ok": True}
        for options in ([], ["--climate-inputs", "--climate-targets", "--schedule-timezone"]):
            with endpoint(capture_routes, boot) as (source, reads), endpoint({status_path: target_status}, boot) as (target, previews):
                cli("check_ota.py", source, "--board-id", BOARD, "--revision", "0",
                    "--configuration-backup", str(archive), "--mqtt-inputs", *options)
                manifest = cli("configuration_backup.py", str(archive))
                self.assertEqual((manifest["version"], manifest["mqtt_inputs"]), (5, [binding]))
                self.assertEqual(cli("configuration_backup.py", str(archive), "--mqtt-inputs-only"),
                                 {"format": "grova-mqtt-inputs", "version": 1, "cube_id": BOARD, "inputs": [binding]})
                self.assertEqual("climate_inputs" in manifest, bool(options))
                report = cli("preview_configuration.py", str(archive), target)
                self.assertEqual(report["mqtt_inputs"], dict(current=[], archived=[binding], matches=False))
        with ZipFile(archive) as bundle:
            members = {name: bundle.read(name) for name in bundle.namelist()}
        manifest["mqtt_inputs"][0]["signal"] = "climate.temperature_c"
        with ZipFile(archive, "w") as bundle:
            for name, data in members.items():
                bundle.writestr(name, json.dumps(manifest) if name == bundles.MANIFEST else data)
        with self.assertRaisesRegex(ValueError, "MQTT input digest"):
            bundles.verify(archive)

        for state, enabled in ((capture_routes[status_path], False), (target_status, True)):
            state["settings_checks"] = {**state.get("settings_checks", {}), "clock": True}
            state["rtc"] = {"enabled": enabled}
        for options in ([], ["--mqtt-inputs", "--climate-inputs", "--schedule-timezone", "--climate-targets"]):
            with endpoint(capture_routes, boot) as (source, _), endpoint({status_path: target_status}, boot) as (target, _):
                cli("check_ota.py", source, "--board-id", BOARD, "--revision", "0",
                    "--configuration-backup", str(archive), "--rtc-setting", *options)
                manifest = cli("configuration_backup.py", str(archive))
                self.assertEqual(manifest["version"], 6)
                self.assertIs(manifest["rtc_enabled"], False)
                self.assertEqual("mqtt_inputs" in manifest, bool(options))
                self.assertEqual(cli("preview_configuration.py", str(archive), target)["rtc_enabled"],
                                 dict(current=True, archived=False, matches=False))
        for state in ({"rtc": {"enabled": True}}, {"settings_checks": {"clock": False}, "rtc": {"enabled": True}},
                      {"settings_checks": {"clock": True}, "rtc": {"enabled": 1}}):
            with self.assertRaises(ValueError):
                bundles.read_rtc_enabled(state)

        capture_routes[status_path].update(ota_hostname="old-001122AABBCC", ota_hostname_prefix="pending",
                                           ota_hostname_settings_ok=True)
        target_status.update(ota_hostname_prefix="", ota_hostname_settings_ok=True)
        for options in ([], ["--rtc-setting", "--mqtt-inputs", "--climate-inputs", "--climate-targets", "--schedule-timezone"]):
            with endpoint(capture_routes, boot) as (source, _), endpoint({status_path: target_status}, boot) as (target, _):
                receipt = cli("check_ota.py", source, "--board-id", BOARD, "--revision", "0",
                              "--configuration-backup", str(archive), "--hostname-setting", *options)
                self.assertEqual(receipt["saved_ota_hostname_prefix"], "pending")
                manifest = cli("configuration_backup.py", str(archive))
                self.assertEqual((manifest["version"], manifest["saved_ota_hostname_prefix"]), (7, "pending"))
                self.assertEqual("rtc_enabled" in manifest, bool(options))
                self.assertEqual(cli("preview_configuration.py", str(archive), target)["saved_ota_hostname_prefix"],
                                 dict(current="", archived="pending", matches=False))
        with ZipFile(archive) as bundle:
            members = {name: bundle.read(name) for name in bundle.namelist()}
        manifest["saved_ota_hostname_prefix"] = "other"
        with ZipFile(archive, "w") as bundle:
            for name, data in members.items():
                bundle.writestr(name, json.dumps(manifest) if name == bundles.MANIFEST else data)
        with self.assertRaisesRegex(ValueError, "prefix digest"):
            bundles.verify(archive)
        for state in ({}, {"ota_hostname_settings_ok": 1, "ota_hostname_prefix": ""},
                      {"ota_hostname_settings_ok": True, "ota_hostname_prefix": "x" * 25}):
            with self.assertRaises(ValueError):
                bundles.read_hostname_prefix(state)

        original = {"controller": "SH1107", "rotation": 3, "offset": 127}
        active = {"controller": "SSD1317", "rotation": 0, "offset": 80}
        capture_routes[status_path]["display"] = dict(original, extra="private")
        target_status["display"] = active
        for options in ([], ["--hostname-setting", "--rtc-setting"]):
            with endpoint(capture_routes, boot) as (source, _), endpoint({status_path: target_status}, boot) as (target, _):
                receipt = cli("check_ota.py", source, "--board-id", BOARD, "--revision", "0",
                              "--configuration-backup", str(archive), "--display-geometry", *options)
                self.assertEqual(receipt["display_geometry"], original)
                path = archive.with_suffix(".json")
                path.write_text(json.dumps(receipt))
                manifest = cli("configuration_backup.py", str(archive), "--capture-receipt", str(path))
                self.assertEqual((manifest["version"], manifest["display_geometry"]), (8, original))
                self.assertEqual("saved_ota_hostname_prefix" in manifest, bool(options))
                self.assertEqual(cli("preview_configuration.py", str(archive), target)["display_geometry"],
                                 dict(current=active, archived=original, matches=False))
        with ZipFile(archive) as bundle:
            members = {name: bundle.read(name) for name in bundle.namelist()}
        manifest["display_geometry"] = active
        with ZipFile(archive, "w") as bundle:
            for name, data in members.items():
                bundle.writestr(name, json.dumps(manifest) if name == bundles.MANIFEST else data)
        with self.assertRaisesRegex(ValueError, "geometry digest"):
            bundles.verify(archive)

    def test_history_limit_archive_only_tracks_the_saved_policy(self):
        registry = dict(format="grova-virtual-climate", version=1, controller=BOARD.removeprefix("grova-core-"),
                        next_id=1, items=[])
        equipment = dict(format="grova-core-equipment", version=1, hardware_profile=STATUS["hardware_profile"],
                         firmware_version=STATUS["firmware_version"], configuration=dict(revision=0, equipment=[], fan_ports=[]))
        exports = dict(virtual=registry, equipment=equipment, dashboard=dict(version=1, revision=0, layout=None))
        archive = self.image.with_suffix(".zip")
        settings = dict(settings_ok=True, limit="weekly", weekly=False, extra="private")
        status = dict(STATUS, boot_session_id="01"*8, virtual_sensors=dict(settings_ok=True, revision=1),
                      history_retention=settings)
        args = ("--configuration-backup", str(archive), "--history-limit")
        code, out, error = self.run_check(status, *args, **exports,
                                          after_status=dict(status, history_retention=dict(settings, weekly=True)))
        self.assertEqual(code, 0, error)
        receipt = json.loads(out)
        self.assertEqual(receipt["history_limit"], "weekly")
        self.assertNotIn("private", out)
        manifest = bundles.verify(archive)
        self.assertEqual((manifest["version"], manifest["history_limit"]), (9, "weekly"))
        self.assertNotIn("private", json.dumps(manifest))
        bundles.match_capture(manifest, receipt)
        with self.assertRaises(ValueError):
            bundles.match_capture(manifest, dict(receipt, history_limit="live"))
        original = archive.read_bytes()
        for change in ({"limit": "daily"}, {"settings_ok": 1}, {"limit": "unverified"}, {"limit": {}}, {"limit": None}):
            code, out, _ = self.run_check(status, *args, **exports,
                                           after_status=dict(status, history_retention=dict(settings, **change)))
            self.assertNotEqual(code, 0)
            self.assertEqual((out, archive.read_bytes()), ("", original))
        with ZipFile(archive) as bundle:
            members = {name: bundle.read(name) for name in bundle.namelist()}
        manifest["history_limit"] = "live"
        with ZipFile(archive, "w") as bundle:
            for name, data in members.items():
                bundle.writestr(name, json.dumps(manifest) if name == bundles.MANIFEST else data)
        with self.assertRaisesRegex(ValueError, "retention digest"):
            bundles.verify(archive)

    def test_display_geometry_change_during_capture_preserves_previous_archive(self):
        geometry = dict(controller="SSD1317", rotation=0, offset=80)
        status = dict(STATUS, boot_session_id="01"*8, virtual_sensors=dict(settings_ok=True, revision=1), display=geometry)
        registry = dict(format="grova-virtual-climate", version=1, controller=BOARD.removeprefix("grova-core-"),
                        next_id=1, items=[])
        equipment = dict(format="grova-core-equipment", version=1, hardware_profile=STATUS["hardware_profile"],
                         firmware_version=STATUS["firmware_version"], configuration=dict(revision=0, equipment=[], fan_ports=[]))
        archive = self.image.with_suffix(".zip")
        archive.write_bytes(b"prior")
        result, out, error = self.run_check(status, "--configuration-backup", str(archive), "--display-geometry",
                                            virtual=registry, equipment=equipment,
                                            dashboard=dict(version=1, revision=0, layout=None),
                                            after_status=dict(status, display=dict(geometry, offset=81)))
        self.assertNotEqual(result, 0)
        self.assertIn("changed", error)
        self.assertEqual((out, archive.read_bytes()), ("", b"prior"))

    def test_display_geometry_bounds_and_mid_preview_change(self):
        for controller, limit in (("SSD1317", 95), ("SSD1306", 63), ("SSD1312", 63), ("SH1107", 127)):
            geometry = dict(controller=controller, rotation=3, offset=limit)
            self.assertEqual(bundles.validate_display_geometry(geometry), geometry)
            for change in (dict(offset=-1), dict(offset=limit+1), dict(offset=True), dict(rotation=4),
                           dict(rotation=0.0), dict(controller=[]), dict(controller="unknown"), dict(extra=True)):
                with self.subTest(controller=controller, change=change), self.assertRaises(ValueError):
                    bundles.validate_display_geometry(dict(geometry, **change))
        status = {**STATUS, "display": geometry, "boot_session_id": "01"*8, "virtual_sensors": {"revision": 2}}
        equipment = {"configuration": {"equipment": [], "fan_ports": []}}
        source = ({"cube_id": BOARD, "display_geometry": geometry}, equipment, {}, None)
        last = dict(status, display=dict(geometry, rotation=0))
        replies = [dict(valid=True, scope=scope, expected_revision=revision, boot_session_id=status["boot_session_id"])
                   for scope, revision in (("virtual_sensors", 2), ("equipment", 0))]
        with (patch.object(preflight, "read_verified_backup", return_value=source),
              patch.object(preflight, "get_status", side_effect=[status, last]),
              patch.object(preflight, "request_json", side_effect=replies)):
            with self.assertRaisesRegex(ValueError, "geometry changed"):
                preflight.preview_configuration(None, "http://fixture")

    def test_rule_preview_names_missing_and_changed_external_assignments(self):
        temp, light = "climate.temperature_c", "light.lux"
        equipment = {"configuration": {"equipment": [{"id": "dev2", "automation": {"rules": [
            {"source": "mqtt/room", "signal": temp}, {"source": "mqtt/leaf", "signal": light}]}}],
            "fan_ports": [{"automation": {"rules": [{"source": "SHT4x@ch1/0x44", "signal": temp, "source_policy":
                          {"sources": ["SHT4x@ch1/0x44", "mqtt/room"], "signal": temp,
                           "quorum": 1, "max_spread": 2}}]}}, {}]}}
        current = {"inputs_ok": True, "inputs": [{"id": "room", "source": "mqtt/room", "signal": light}]}
        boot = "ab"*8
        status = {**STATUS, "boot_session_id": boot, "virtual_sensors": {"revision": 2}, "mqtt": current}
        saved = [{"id": "room", "signal": temp}, {"id": "leaf", "signal": light}]
        def preview(manifest, first, last):
            replies = [dict(valid=True, scope=scope, expected_revision=revision, boot_session_id=boot)
                       for scope, revision in (("virtual_sensors", 2), ("equipment", 0))]
            with (patch.object(preflight, "read_verified_backup", return_value=(manifest, equipment, {}, None)),
                  patch.object(preflight, "get_status", side_effect=[first,last]),
                  patch.object(preflight, "request_json", side_effect=replies)):
                return preflight.preview_configuration(None, "http://fixture")
        manifest = {"cube_id": BOARD, "mqtt_inputs": saved}
        report = preview(manifest, status, status)
        leaf, room = report["mqtt_rule_dependencies"]
        self.assertEqual((leaf["current_signal"], leaf["archived_matches"]), (None, True))
        self.assertEqual((room["current_signal"], room["current_matches"], room["archived_matches"]), (light, False, True))
        self.assertEqual(room["rules"], [{"slot": "dev2", "priority": 1, "source_order": 1},
                                        {"slot": "FAN1", "priority": 1, "source_order": 2}])
        self.assertTrue(report["compatible"])
        unavailable = {**status, "mqtt": {}}
        old = preview({"cube_id": BOARD}, unavailable, unavailable)["mqtt_rule_dependencies"]
        self.assertNotIn("current_signal", old[0])
        self.assertNotIn("archived_signal", old[0])
        with self.assertRaisesRegex(ValueError, "MQTT bindings changed"):
            preview({"cube_id": BOARD}, status, unavailable)

    def test_mqtt_input_capture_compares_only_persisted_bindings(self):
        def capture(first, last):
            return self.run_check({**STATUS, "mqtt": first}, "--mqtt-inputs", "--dashboard-layout",
                                  dashboard={"version": 1, "revision": 0, "layout": None}, after_status={**STATUS, "mqtt": last})
        row = {"id": "lux", "source": "mqtt/lux", "signal": "light.lux", "quality": "missing"}
        other = {**row, "id": "aux", "source": "mqtt/aux"}
        first = {"inputs_ok": True, "inputs": [row, other]}
        code, stdout, err = capture(first, {**first, "inputs": [other, {**row, "quality": "valid", "value": 500}]})
        self.assertEqual(code, 0, err)
        self.assertEqual(json.loads(stdout)["mqtt_inputs"], [{"id": name, "signal": "light.lux"} for name in ("aux", "lux")])
        for invalid in ([row], [row, row], [{**row, "source": "wrong"}], [{**row, "signal": "bad"}], None):
            self.assertEqual(capture(first, {**first, "inputs": invalid})[0], 2)
        self.assertEqual(capture(first, {**first, "inputs_ok": False})[0], 2)

    def test_climate_inputs_distinguish_configuration_from_selected_readings(self):
        pair = dict(input_mode="fixed", temperature_source="SHT4x@root/0x44", humidity_source="SCD41@ch2/0x62")
        status = {**STATUS, "optional_settings_checks": {"climate_inputs": True}, "virtual_climate": pair}
        layout = {"version": 1, "revision": 0, "layout": None}
        def capture(first, last):
            return self.run_check(first, "--climate-inputs", "--dashboard-layout", dashboard=layout, after_status=last)
        for changed in ({"input_mode": "auto"}, {"humidity_source": "SHT4x@root/0x44"},
                        {"humidity_source": "x"*40}, {"temperature_source": None}, {"input_mode": "unknown"}):
            self.assertEqual(capture(status, {**status, "virtual_climate": {**pair, **changed}})[0], 2)
        self.assertEqual(capture(status, {**status, "optional_settings_checks": {"climate_inputs": False}})[0], 2)
        auto = {**status, "virtual_climate": {**pair, "input_mode": "auto"}}
        code, stdout, error = capture(auto, {**auto, "virtual_climate": {"input_mode": "auto", "humidity_source": None}})
        self.assertEqual(code, 0, error)
        self.assertEqual(json.loads(stdout)["climate_inputs"], {"mode": "auto"})

        first = {**auto, "boot_session_id": "ab"*8, "virtual_sensors": {"revision": 2}}
        equipment = {"configuration": {"equipment": [], "fan_ports": []}}
        bundle = ({"cube_id": BOARD, "climate_inputs": {"mode": "auto"}}, equipment, {}, None)
        replies = [dict(valid=True, scope=scope, expected_revision=revision, boot_session_id=first["boot_session_id"])
                   for scope, revision in (("virtual_sensors", 2), ("equipment", 0))]
        with (patch.object(preflight, "read_verified_backup", return_value=bundle),
              patch.object(preflight, "get_status", side_effect=[first, {**first, "virtual_climate": pair}]),
              patch.object(preflight, "request_json", side_effect=replies),
              self.assertRaisesRegex(ValueError, "Climate inputs changed")):
            preflight.preview_configuration(None, "http://fixture")

    def test_climate_target_scope_checks_types_and_readiness(self):
        targets = {"humidity_pct": 0, "temperature_c": -20}
        first = {**STATUS, "targets": targets, "optional_settings_checks": {"targets": True}}
        self.assertEqual(self.run_check(first, "--climate-targets")[0], 0)
        for invalid in ({"optional_settings_checks": {"targets": False}}, {"optional_settings_checks": {}},
                        {"targets": {**targets, "other": 1}}, {"targets": {**targets, "humidity_pct": True}},
                        {"targets": {**targets, "temperature_c": 61}}):
            self.assertEqual(self.run_check({**first, **invalid}, "--climate-targets")[0], 2)
        changed = {**first, "targets": {**targets, "temperature_c": 24}}
        result, output, _ = self.run_check(first, "--climate-targets", "--dashboard-layout",
                                          dashboard={"version": 1, "revision": 0, "layout": None}, after_status=changed)
        self.assertEqual((result, output), (2, ""))

    def test_archive_layout_limit_includes_the_saved_revision(self):
        cards = {key: [] for key in ("hidden", "order", "wide", "sources", "sourceCards")}
        record = {"version": 1, "revision": 9, "layout": cards}
        cards["order"] = ["a" * 100] * 78 + ["z"]
        remaining = 8192 - len(json.dumps(record, separators=(",", ":")))
        self.assertLessEqual(1 + remaining, 100)
        cards["order"][-1] += "z" * remaining
        self.assertEqual(len(json.dumps(record, separators=(",", ":"))), 8192)
        equipment = {"format": "grova-core-equipment", "version": 1, "hardware_profile": "grova_founder_s3",
                     "firmware_version": STATUS["firmware_version"], "configuration": {"revision": 0, "equipment": [], "fan_ports": []}}
        registry = {"format": "grova-virtual-climate", "version": 1, "controller": BOARD.removeprefix("grova-core-"),
                    "next_id": 1, "items": []}
        receipt = {"cube_id": BOARD, "firmware_version": STATUS["firmware_version"], "firmware_elf_sha256": ELF_SHA256,
                   "boot_session_id": "01" * 8, "equipment_revision": 0, "virtual_sensors_revision": 0,
                   "equipment_sha256": bundles.json_digest(equipment["configuration"]), "virtual_sensors_sha256": bundles.json_digest(registry)}
        path = self.image.with_suffix(".zip")
        for revision in (9, 10):
            record["revision"] = revision
            receipt.update(dashboard_layout_revision=revision, dashboard_layout_sha256=bundles.json_digest(record))
            if revision == 9:
                bundles.write_backup(path, receipt, equipment, registry, record)
                self.assertEqual(bundles.read_verified_backup(path)[3], cards)
                saved = path.read_bytes()
            else:
                with self.assertRaisesRegex(ValueError, "8 KiB"):
                    bundles.write_backup(path, receipt, equipment, registry, record)
                self.assertEqual(path.read_bytes(), saved)

    def test_damaged_compressed_member_stops_both_clis_before_controller_access(self):
        path = self.image.with_suffix(".zip")
        with ZipFile(path, "w", compression=bundles.ZIP_DEFLATED) as archive:
            archive.writestr(bundles.MANIFEST, '{"format":"grova-configuration-backup","version":1}')
            info = archive.getinfo(bundles.MANIFEST)
            start = info.header_offset + len(info.FileHeader())
        damaged = bytearray(path.read_bytes())
        damaged[start] |= 0b110  # Damaged block type in the compressed member.
        path.write_bytes(damaged)
        for cli, args in ((bundles, [str(path)]), (preflight, [str(path), "http://unused.test"])):
            with (self.subTest(cli=cli.__name__), patch.object(sys, "argv", [cli.__name__, *args]),
                  patch.object(sys, "stdout", new_callable=io.StringIO) as out,
                  patch.object(sys, "stderr", new_callable=io.StringIO) as err,
                  patch.object(preflight, "get_status") as read_status, self.assertRaises(SystemExit) as exit_status):
                cli.main()
            self.assertEqual(exit_status.exception.code, 1)
            self.assertEqual(out.getvalue(), "")
            self.assertEqual(err.getvalue().strip(), "Damaged configuration backup member: manifest.json")
            read_status.assert_not_called()
        self.assertEqual(path.read_bytes(), damaged)

    def progress_status(self, *, armed):
        return dict(oled_language="de", local_records={
            "profile_phase": [1, 5], "usage_meters": [1, 7], "sensor_offsets": [2, 8]},
            profile_phase=dict(settings_ok=True, revision=1, count=2, armed=armed, counting=False, unsaved=False,
                               active_s=3, saved_active_s=3, profile_id="private-profile"),
            usage_meters=dict(settings_ok=True, revision=1, items=[
                dict(output="OUT5_1", state="counting" if armed else "saved", starts=1, saved_starts=1,
                     on_ms=180, saved_on_ms=180)]))

    def test_unsaved_progress_cannot_be_certified_by_record_checksums(self):
        status = dict(STATUS, **self.progress_status(armed=True))
        def check(**changes):
            return self.run_check({**status, **changes}, "--require-saved-progress")
        self.assertNotIn("private-profile", check()[1])
        phase, meters = status["profile_phase"], status["usage_meters"]
        for change in ({"count": False}, {"revision": 2}, {"unsaved": True}, {"counting": True},
                       {"active_s": 4}, {"armed": 0}, {"saved_active_s": 3.0}, {"count": 0}):
            with self.subTest(phase=change):
                self.assertEqual(check(profile_phase={**phase, **change})[:2], (2, ""))
        item = meters["items"][0]
        for change in ({"starts": 2}, {"on_ms": 181}, {"saved_starts": True}, {"state": "counter_invalid"},
                       {"starts": 0, "saved_starts": 0},
                       {"state": "assignment_changed"}, {"output": "unknown"}):
            with self.subTest(meter=change):
                self.assertEqual(check(usage_meters=dict(meters, items=[{**item, **change}]))[:2], (2, ""))
        self.assertEqual(check(usage_meters=dict(meters, items=[item, item]))[:2], (2, ""))
        empty = dict(settings_ok=True, revision=0)
        self.assertEqual(check(profile_phase=dict(empty, count=0), usage_meters=dict(empty, items=[]),
                               local_records=dict.fromkeys(status["local_records"], [0, 0]))[0], 0)

    def test_recovery_with_failed_boot_on_the_other_slot(self):
        directory = self.image.parent
        archive, before, recovered = (directory / name for name in ("backup.zip", "before.json", "recovered.json"))
        candidate, failed = directory / "candidate.bin", directory / "failed.json"
        self.image.write_bytes(ota_image(identity=b"\x1eGROVA-FOUNDER-S3:v1.0.0\x00"))
        candidate.write_bytes(ota_image(elf=b"\x73"*32, identity=b"\x1eGROVA-FOUNDER-S3:v1.1.0\x00"))
        status = dict(STATUS, boot_session_id="01"*8, chip_revision=0, firmware_version="v1.0.0",
                      firmware_image_sha256=self.image.read_bytes()[-32:].hex(),
                      firmware_ota=dict(running_slot="ota_0", state="valid"),
                      healthy=True, settings_ok=True, schedule_resume_pending=False, schedule_run_enabled=False,
                      pause_save_failed=False, virtual_sensors=dict(settings_ok=True, revision=4),
                      outputs=[dict(row, voltage_setpoint=0) for row in STATUS["outputs"]])
        equipment = dict(format="grova-core-equipment", version=1, hardware_profile=status["hardware_profile"],
                         firmware_version="v1.0.0", configuration=dict(revision=0, equipment=[], fan_ports=[]))
        virtual = dict(format="grova-virtual-climate", version=1, controller=BOARD.removeprefix("grova-core-"),
                       next_id=1, items=[])
        code, output, error = self.run_check(status, "--require-valid-slot", "--require-healthy",
            "--require-zero-analog-setpoints", "--require-running-image", "--application", str(self.image),
            "--configuration-backup", str(archive), equipment=equipment, virtual=virtual,
            dashboard=dict(version=1, revision=0, layout=None))
        self.assertEqual(code, 0, error)
        before.write_text(output)
        recovered.write_text(json.dumps(dict(json.loads(output), boot_session_id="03"*8)))
        ota = dict(running_slot="ota_1", state="pending_verify", acceptance="confirmation_failed")
        rejected = dict(status, firmware_version="v1.1.0", firmware_elf_sha256="73"*32,
                        firmware_image_sha256=candidate.read_bytes()[-32:].hex(), boot_session_id="02"*8,
                        firmware_ota=ota, ota_ready=False, healthy=False, warning="OTA_BOOT", active_faults=["OTA_BOOT"])
        cli = [sys.executable, Path(check_ota.__file__).with_name("verify_soak_update.py"), archive, recovered,
               self.image, "--board-id", BOARD, "--expect-slot", "ota_0", "--capture-receipt", before]

        def check(snapshot, image=candidate):
            failed.write_text(json.dumps(snapshot))
            return subprocess.run([*cli, "--verify-recovery", "--failed-boot", failed, image],
                                  text=True, capture_output=True)

        result = check(rejected)
        self.assertEqual(result.returncode, 0, result.stderr)
        report = json.loads(result.stdout)
        self.assertEqual(report["outcome"], "previous_image_running")
        self.assertEqual(report["failed_boot"]["application_sha256"], hashlib.sha256(candidate.read_bytes()).hexdigest())
        self.assertEqual(report["failed_boot"]["boot_session_id"], "02"*8)
        self.assertNotIn("rollback", report)
        for observation in (dict(ota, state="valid"), dict(ota, acceptance="safety_failed")):
            result = check(dict(rejected, firmware_ota=observation))
            self.assertEqual(result.returncode, 0, result.stderr)
            self.assertEqual(json.loads(result.stdout)["failed_boot"]["state"], observation["state"])
        self.assertEqual(check(rejected, self.image).returncode, 1)
        for change in (dict(cube_id="wrong"), dict(chip_revision=1), dict(boot_session_id="01"*8),
                       dict(boot_session_id="03"*8), dict(firmware_ota=dict(ota, running_slot="ota_0")),
                       dict(firmware_ota=dict(ota, acceptance="accepted")), dict(firmware_elf_sha256=ELF_SHA256),
                       dict(firmware_image_sha256=status["firmware_image_sha256"]), dict(ota_ready=True),
                       dict(healthy=True), dict(active_faults=[]), dict(pause_save_failed=True),
                       dict(firmware_ota=dict(ota, acceptance="safety_failed", state="valid")),
                       dict(fan2=dict(current_pct=1)), dict(outputs=STATUS["outputs"])):
            with self.subTest(change=change):
                result = check(dict(rejected, **change))
                self.assertEqual((result.returncode, result.stdout), (1, ""), result.stderr)
                self.assertNotIn("Traceback", result.stderr)
        misuse = subprocess.run([*cli, "--failed-boot", failed, candidate], text=True, capture_output=True)
        self.assertEqual(misuse.returncode, 2)

    def test_strict_handoff_and_previous_image_are_distinct_cli_results(self):
        archive = self.image.with_suffix(".zip")
        before = self.image.with_name("before.json")
        after = self.image.with_name("after.json")
        previous = self.image.with_name("old.bin")
        previous.write_bytes(ota_image(identity=b"\x1eGROVA-FOUNDER-S3:v1.0.0\x00"))
        self.image.write_bytes(ota_image(identity=b"\x1eGROVA-FOUNDER-S3:v1.1.0\x00"))
        status = dict(STATUS, boot_session_id="01"*8, chip_revision=0, firmware_version="v1.0.0",
                      firmware_image_sha256=previous.read_bytes()[-32:].hex(),
                      firmware_ota={"running_slot": "ota_0", "state": "valid"},
                      virtual_sensors={"settings_ok": True, "revision": 4},
                      healthy=True, settings_ok=True, schedule_run_enabled=False, pause_save_failed=False,
                      schedule_resume_pending=False,
                      outputs=[{**row, "voltage_setpoint": 0} for row in STATUS["outputs"]])
        registry = {"format": "grova-virtual-climate", "version": 1, "controller": BOARD.removeprefix("grova-core-"),
                    "next_id": 1, "items": []}
        equipment = {"format": "grova-core-equipment", "version": 1, "hardware_profile": STATUS["hardware_profile"],
                     "firmware_version": status["firmware_version"],
                     "configuration": {"revision": 0, "equipment": [], "fan_ports": []}}
        options = ("--require-running-image", "--require-healthy", "--require-zero-analog-setpoints",
                   "--require-saved-progress")
        status.update(self.progress_status(armed=True))
        exports = dict(equipment=equipment, virtual=registry, dashboard={"version": 1, "revision": 0, "layout": None})
        code, output, error = self.run_check(status, *options, "--configuration-backup", str(archive),
                                             "--require-valid-slot", "--application", str(previous), **exports)
        self.assertEqual(code, 0, error)
        before.write_text(output, encoding="utf-8")
        original = json.loads(output)
        cli = [sys.executable, str(Path(check_ota.__file__).with_name("verify_soak_update.py")), str(archive),
               str(after)]
        for recover in (False, True):
            application = previous if recover else self.image
            slot = "ota_0" if recover else "ota_1"
            mode = "--verify-recovery" if recover else "--require-handoff"
            other = "--require-handoff" if recover else "--verify-recovery"
            next_boot = dict(status, boot_session_id="02"*8, firmware_version="v1.0.0" if recover else "v1.1.0",
                             firmware_image_sha256=application.read_bytes()[-32:].hex())
            if not recover:
                next_boot["firmware_ota"] = {"running_slot": slot, "state": "valid", "acceptance": "accepted"}
            next_boot.update(self.progress_status(armed=False))
            equipment["firmware_version"] = next_boot["firmware_version"]
            code, output, error = self.run_check(
                next_boot, *options, "--application", str(application), "--equipment", "--dashboard-layout",
                "--virtual-sensors", "--require-valid-slot" if recover else "--require-accepted", **exports)
            self.assertEqual(code, 0, error)
            post = json.loads(output)
            after.write_text(output, encoding="utf-8")
            command = [*cli, str(application), "--board-id", BOARD, "--expect-slot", slot,
                       "--capture-receipt", str(before)]
            result = subprocess.run([*command, mode], text=True, capture_output=True)
            self.assertEqual(result.returncode, 0, result.stderr)
            report = json.loads(result.stdout)
            self.assertEqual(report["outcome"], "previous_image_running" if recover else "new_boot_accepted")
            self.assertEqual("recording_args" in report, not recover)
            self.assertEqual(report["slot_changed"], not recover)
            self.assertTrue(report["boot_changed"])
            self.assertEqual(report["firmware_image_sha256"], next_boot["firmware_image_sha256"])
            self.assertNotIn("signed_release", report)
            self.assertEqual(report["backup_scopes"]["matched"], ["equipment", "virtual_sensors", "dashboard_layout"])
            self.assertEqual(len(report["backup_scopes"]["omitted"]), 8)
            incomplete = subprocess.run([*command, mode, "--require-all-backup-scopes"], text=True, capture_output=True)
            self.assertEqual((incomplete.returncode, incomplete.stdout), (1, ""))
            self.assertIn("history_limit", incomplete.stderr)
            strict_local = [*command, mode, "--require-local-settings"]
            for omitted in ("oled_language", "local_records", "local_progress", None):
                before.write_text(json.dumps({k: v for k, v in original.items() if k != omitted}))
                after.write_text(json.dumps({k: v for k, v in post.items() if k != omitted}))
                checked = subprocess.run(strict_local, text=True, capture_output=True)
                if omitted:
                    self.assertEqual((checked.returncode, checked.stdout), (1, ""))
                    self.assertIn("local record", checked.stderr)
                else:
                    self.assertEqual(checked.returncode, 0, checked.stderr)
                    self.assertTrue(json.loads(checked.stdout)["local_records_matched"])
                    self.assertTrue(json.loads(checked.stdout)["oled_language_matched"])
                    self.assertTrue(json.loads(checked.stdout)["local_progress_matched_disarmed"])
            before.write_text(json.dumps(original))
            after.write_text(output, encoding="utf-8")
            self.check_all_scopes(status, next_boot, previous, application, exports, slot, mode)
            if not recover:
                for candidate in (previous, application):
                    result = subprocess.run([*command, mode, "--recovery-application", str(candidate)],
                                            text=True, capture_output=True)
                    if candidate == previous:
                        self.assertEqual(result.returncode, 0, result.stderr)
                        verified = json.loads(result.stdout)
                        self.assertFalse(verified["same_release"])
                        self.assertEqual(verified["recovery_application"]["application_sha256"],
                                         original["application_sha256"])
                    else:
                        self.assertEqual((result.returncode, result.stdout), (1, ""))
                        self.assertIn("running image", result.stderr)
            if not recover and shutil.which("ssh-keygen"):
                self.check_signed_handoff(command)
            for field in ("profile_phase", "usage_meters"):
                restarted = {**post["local_progress"], field: original["local_progress"][field]}
                after.write_text(json.dumps(dict(post, local_progress=restarted)))
                failed = subprocess.run(strict_local, text=True, capture_output=True)
                self.assertEqual((failed.returncode, failed.stdout), (1, ""))
                self.assertIn("restarted", failed.stderr)
            for check, receipt in [(other, post), (mode, {**post, "boot_session_id": original["boot_session_id"]}),
                                   (mode, {**post, "equipment_revision": 1}),
                                   (mode, {**post, "firmware_image_sha256": original["application_sha256"]}),
                                   (mode, {k: v for k, v in post.items() if k != "pause_save_failed"})]:
                after.write_text(json.dumps(receipt), encoding="utf-8")
                failed = subprocess.run([*command, check], text=True, capture_output=True)
                self.assertEqual((failed.returncode, failed.stdout), (1, ""))
                self.assertNotIn("Traceback", failed.stderr)

    def check_all_scopes(self, status, next_boot, previous, application, exports, slot, mode):
        archive = previous.with_name("all.zip")
        before, after = previous.with_name("all-before.json"), previous.with_name("all-after.json")
        settings = dict(schedule_timezone="UTC", schedule_timezones=["UTC"], settings_checks={"clock": True},
                        rtc={"enabled": True}, optional_settings_checks={"climate_inputs": True, "targets": True},
                        targets={"temperature_c": 24, "humidity_pct": 65}, virtual_climate={"input_mode": "auto"},
                        mqtt={"inputs_ok": True, "inputs": [], "user": "private"},
                        display={"controller": "SH1107", "rotation": 0, "offset": 1},
                        ota_hostname_settings_ok=True, ota_hostname_prefix="",
                        history_retention={"settings_ok": True, "limit": "monthly"})
        for data, binary, path in ((status, previous, before), (next_boot, application, after)):
            saved = ["--configuration-backup", str(archive)] if path == before else []
            options = ["--require-accepted" if data["firmware_ota"].get("acceptance") else "--require-valid-slot",
                       "--require-running-image", "--require-healthy", "--require-zero-analog-setpoints",
                       "--all-backup-scopes", "--application", str(binary), *saved]
            equipment = dict(exports["equipment"], firmware_version=data["firmware_version"])
            code, output, error = self.run_check(dict(data, **settings), *options, **{**exports, "equipment": equipment})
            self.assertEqual(code, 0, error)
            self.assertNotIn("private", output)
            path.write_text(output, encoding="utf-8")
        args = [sys.executable, str(Path(check_ota.__file__).with_name("verify_soak_update.py")),
                str(archive), str(after), str(application), "--board-id", BOARD, "--expect-slot", slot,
                "--capture-receipt", str(before), mode, "--require-all-backup-scopes"]
        result = subprocess.run(args, text=True, capture_output=True)
        self.assertEqual(result.returncode, 0, result.stderr)
        scopes = json.loads(result.stdout)["backup_scopes"]
        self.assertEqual(scopes["omitted"], [])
        self.assertEqual(len(set(scopes["matched"])), 11)
        report = json.loads(after.read_text(encoding="utf-8"))
        report["rtc_enabled"] = False
        after.write_text(json.dumps(report), encoding="utf-8")
        rejected = subprocess.run(args, text=True, capture_output=True)
        self.assertEqual((rejected.returncode, rejected.stdout), (1, ""))
        self.assertIn("rtc_enabled", rejected.stderr)

    def check_signed_handoff(self, command):
        folder = self.image.parent
        private = folder / "publisher"
        key = private.with_suffix(".pub")
        subprocess.run(["ssh-keygen", "-q", "-t", "ed25519", "-N", "", "-f", str(private)],
                       check=True, capture_output=True, timeout=10)
        def package(name, data, namespace=OTA_SIGNATURE_NAMESPACE):
            target = folder / name
            target.mkdir()
            app = target / "stable.bin"
            app.write_bytes(data)
            catalog = target / "releases.json"
            create_catalog(catalog, {"stable": app})
            bundle = target / "bundle.zip"
            with ZipFile(bundle, "w") as out:
                out.write(catalog, "releases.json")
                out.write(app, "stable.bin")
                if namespace:
                    signed = subprocess.run(["ssh-keygen", "-Y", "sign", "-f", str(private), "-n", namespace],
                                            input=catalog.read_bytes(), capture_output=True, timeout=10, check=True)
                    out.writestr("releases.json.sig", signed.stdout)
            return str(bundle)

        data = self.image.read_bytes()
        good = package("selected", data)
        opts = ["--require-handoff", "--publisher-key", str(key), "--channel", "stable", "--release-bundle", good]
        result = subprocess.run([*command, *opts], capture_output=True, text=True)
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertEqual(json.loads(result.stdout)["signed_release"],
                         {"channel": "stable", "transition": "upgrade", "catalog_signature_verified": True})
        self.assertNotIn(str(folder), result.stdout)
        other = ota_image(identity=b"\x1eGROVA-FOUNDER-S3:v1.1.0\x00different")
        old = ota_image(identity=b"\x1eGROVA-FOUNDER-S3:v0.9.0\x00")
        for args, error in [
                (opts[:-1] + [package("substitution", other)], "application_sha256"),
                (opts[:-1] + [package("downgrade", old)], "older than"),
                (opts[:-1] + [package("wrong", data, FIRST_FLASH_SIGNATURE_NAMESPACE)], "signature does not match"),
                (opts[:-1] + [package("unsigned", data, None)], "required together"),
                (opts[:-1] + [str(self.image)], "zip file"),
                (opts[:4] + ["beta"] + opts[5:], "No beta"),
                (opts[:-2], "require --require-handoff"),
                (["--verify-recovery", *opts[1:]], "require --require-handoff"),
                (["--allow-channel-switch"], "require --require-handoff")]:
            with self.subTest(error=error):
                failed = subprocess.run([*command, *args], capture_output=True, text=True)
                self.assertNotEqual(failed.returncode, 0)
                self.assertEqual(failed.stdout, "")
                self.assertIn(error, failed.stderr)
                self.assertNotIn("Traceback", failed.stderr)

    def comparison_files(self, **evidence):
        archive = self.image.with_suffix(".zip")
        before = self.image.with_name("before.json")
        after = self.image.with_name("after.json")
        status = {**STATUS, "boot_session_id": "01" * 8, "chip_revision": 0,
                  "firmware_ota": {"running_slot": "ota_0"}, **evidence,
                  "virtual_sensors": {"settings_ok": True, "revision": 4}}
        registry = {"format": "grova-virtual-climate", "version": 1, "controller": BOARD.removeprefix("grova-core-"),
                    "next_id": 1, "items": []}
        equipment = {"format": "grova-core-equipment", "version": 1, "hardware_profile": STATUS["hardware_profile"],
                     "firmware_version": STATUS["firmware_version"],
                     "configuration": {"revision": 0, "equipment": [], "fan_ports": []}}
        code, output, error = self.run_check(status, "--configuration-backup", str(archive),
                                             equipment=equipment, virtual=registry,
                                             dashboard={"version": 1, "revision": 0, "layout": None})
        self.assertEqual(code, 0, error)
        original = json.loads(output)
        self.image.write_bytes(ota_image(identity=b"\x1eGROVA-FOUNDER-S3:v1.2.0\x00"))
        post = {**original, **verify_ota_image(self.image), "healthy": True, "settings_ok": True,
                "boot_session_id": "02" * 8, "analog_setpoints_v": {"0_10V_OUT_1": 0, "0_10V_OUT_2": 0},
                "firmware_ota": {"running_slot": "ota_1", "state": "valid", "acceptance": "accepted"}}
        after.write_text(json.dumps(post))
        command = [sys.executable, str(Path(check_ota.__file__).with_name("verify_soak_update.py")), str(archive), str(after),
                   str(self.image), "--board-id", BOARD, "--expect-slot", "ota_1", "--require-chip-revision"]
        return command, before, after, original, post

    def test_require_pump_records_on_paired_files(self):
        records = dict(manual_events=[1, 9], scheduled_runs=[3, 11], pump_budget=[1, 7])
        command, before, after, original, post = self.comparison_files(pump_records=records)
        before.write_text(json.dumps(original))
        options = [*command, "--require-pump-records", "--capture-receipt", str(before)]
        # Matching journal checksums cannot establish that the new binary has a reader.
        for args in (options, [*command, "--capture-receipt", str(before)]):
            rejected = subprocess.run(args, text=True, capture_output=True)
            self.assertEqual((rejected.returncode, rejected.stdout), (1, ""))
            self.assertIn("pump journal schema 3", rejected.stderr)
        self.image.write_bytes(ota_image(identity=b"\x1eGROVA-FOUNDER-S3:v1.2.0\x00GROVA-PLAN:3\x00"))
        post.update(verify_ota_image(self.image))
        after.write_text(json.dumps(post))
        ok = subprocess.run(options, text=True, capture_output=True)
        self.assertEqual(ok.returncode, 0, ok.stderr)
        self.assertTrue(json.loads(ok.stdout)["pump_records_matched"])
        after.write_text(json.dumps(dict(post, pump_records=dict(records, scheduled_runs=[2, 11]))))
        for args in (options, [*command, "--capture-receipt", str(before)]):
            rejected = subprocess.run(args, text=True, capture_output=True)
            self.assertNotEqual(rejected.returncode, 0)
            self.assertEqual(rejected.stdout, "")
        del original["pump_records"]
        before.write_text(json.dumps(original))
        rejected = subprocess.run(options, text=True, capture_output=True)
        self.assertIn("Missing paired pump record", rejected.stderr)
        self.assertEqual(rejected.stdout, "")

    def test_update_verifier_pins_capture_before_reporting_slot_change(self):
        command, before, after, original, post = self.comparison_files()
        def run(changes, *options):
            before.write_text(json.dumps({**original, **changes}), encoding="utf-8-sig")
            return subprocess.run([*command, "--capture-receipt", str(before), *options], text=True, capture_output=True)
        padded = json.dumps(post).encode("utf-8-sig").ljust(16 * 1024, b" ")
        after.write_bytes(padded + b" ")
        oversized = run({}, "--require-slot-change")
        self.assertNotEqual(oversized.returncode, 0)
        self.assertEqual(oversized.stdout, "")
        self.assertIn("16 KiB", oversized.stderr)
        after.write_bytes(padded)
        ok = run({}, "--require-slot-change")
        self.assertEqual(ok.returncode, 0, ok.stderr)
        result = json.loads(ok.stdout)
        self.assertTrue(result["capture_receipt_matched"] and result["slot_changed"] and result["boot_changed"])
        self.assertEqual((result["preflight_running_slot"], result["preflight_chip_revision"]), ("ota_0", 0))
        for changes, expected in (({"chip_revision": 1}, "chip revision"), ({"paused": 1}, "paused"),
                                  ({"equipment_revision": 1}, "equipment_revision"),
                                  ({"firmware_ota": {}}, "valid running slot"),
                                  ({"firmware_ota": {"running_slot": "ota_1"}}, "different running slot")):
            with self.subTest(changes=changes):
                bad = run(changes, "--require-slot-change")
                self.assertNotEqual(bad.returncode, 0)
                self.assertIn(expected, bad.stderr)
                self.assertEqual(bad.stdout, "")
        missing = subprocess.run([*command, "--require-slot-change"], text=True, capture_output=True)
        self.assertNotEqual(missing.returncode, 0)
        self.assertIn("requires --capture-receipt", missing.stderr)

    def test_optional_capture_receipt_checks_identity_revisions_and_scopes_offline(self):
        archive = self.image.with_suffix(".zip")
        receipt = self.image.with_suffix(".json")
        status = {**STATUS, "boot_session_id": "01" * 8, "virtual_sensors": {"settings_ok": True, "revision": 4},
                  "schedule_timezone": "UTC", "schedule_timezones": ["UTC"]}
        registry = {"format": "grova-virtual-climate", "version": 1, "controller": BOARD.removeprefix("grova-core-"),
                    "next_id": 1, "items": []}
        equipment = {"format": "grova-core-equipment", "version": 1, "hardware_profile": STATUS["hardware_profile"],
                     "firmware_version": STATUS["firmware_version"],
                     "configuration": {"revision": 0, "equipment": [], "fan_ports": []}}
        code, output, error = self.run_check(status, "--configuration-backup", str(archive), "--schedule-timezone",
                                             equipment=equipment, virtual=registry,
                                             dashboard={"version": 1, "revision": 0, "layout": None})
        self.assertEqual(code, 0, error)
        original = json.loads(output)
        receipt.write_text(output, encoding="utf-8-sig")
        cmd = [sys.executable, bundles.__file__, str(archive), "--capture-receipt", str(receipt)]
        padded = receipt.read_bytes().ljust(16 * 1024, b" ")
        receipt.write_bytes(padded)
        self.assertEqual(json.loads(subprocess.check_output(cmd)), bundles.verify(archive))
        receipt.write_bytes(padded + b" ")
        with patch.object(preflight, "get_status") as fetch:
            with self.assertRaisesRegex(ValueError, "16 KiB"):
                preflight.preview_configuration(archive, "http://unused.test", capture_receipt=receipt)
            fetch.assert_not_called()
        receipt.write_text(json.dumps({**original, "cube_id": "grova-core-FFFFFFFFFFFF",
                                       "boot_session_id": "02" * 8, "equipment_revision": 8}))
        with patch.object(preflight, "get_status") as fetch:
            with self.assertRaisesRegex(ValueError, "cube_id: the receipt belongs to another Core"):
                preflight.preview_configuration(archive, "http://unused.test", capture_receipt=receipt)
            fetch.assert_not_called()
        for field, value in (("cube_id", "grova-core-FFFFFFFFFFFF"), ("boot_session_id", "02" * 8),
                             ("equipment_revision", False), ("equipment_sha256", "ab" * 32),
                             ("schedule_timezone", "Asia/Tokyo"), ("climate_inputs", {"mode": "auto"})):
            receipt.write_text(json.dumps({**original, field: value}))
            with self.subTest(field=field), patch.object(preflight, "get_status") as fetch:
                with self.assertRaisesRegex(ValueError, "differs from capture receipt"):
                    preflight.preview_configuration(archive, "http://unused.test", capture_receipt=receipt)
                fetch.assert_not_called()
        without_zone = dict(original)
        del without_zone["schedule_timezone"]
        receipt.write_text(json.dumps(without_zone))
        failed = subprocess.run(cmd, capture_output=True, text=True)
        self.assertEqual((failed.returncode, failed.stdout), (1, ""))

    def test_configuration_archive_publishes_only_complete_scopes(self):
        status = {**STATUS, "boot_session_id": "1234567890abcdef", "virtual_sensors": {"settings_ok": True, "revision": 4}}
        registry = {"format": "grova-virtual-climate", "version": 1, "controller": BOARD.removeprefix("grova-core-"),
                    "next_id": 2, "items": [VIRTUAL_ITEM]}
        equipment = {"format": "grova-core-equipment", "version": 1, "hardware_profile": "grova_founder_s3",
                     "firmware_version": STATUS["firmware_version"], "configuration": {"revision": 0, "equipment": [], "fan_ports": []}}
        cards = {key: [] for key in ("hidden", "order", "wide", "sources", "sourceCards")}
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "backup.zip"
            for revision, layout in ((0, None), (3, cards)):
                record = {"version": 1, "revision": revision, "layout": layout}
                result, stdout, stderr = self.run_check(status, "--configuration-backup", str(path),
                                                        equipment=equipment, virtual=registry, dashboard=record)
                self.assertEqual(result, 0, stderr)
                self.assertNotIn("private-zone", stdout)
                manifest = bundles.verify(path)
                self.assertEqual(manifest["dashboard_layout_revision"], revision)
                self.assertEqual(manifest["equipment_sha256"], json.loads(stdout)["equipment_sha256"])
                with ZipFile(path) as archive:
                    self.assertEqual(bundles.DASHBOARD in archive.namelist(), bool(revision))
                    self.assertEqual(json.loads(archive.read(bundles.EQUIPMENT)), equipment)
                    self.assertEqual(json.loads(archive.read(bundles.VIRTUAL)), registry)
                    self.assertNotIn("192.0.2.1", archive.read(bundles.MANIFEST).decode())
                    if revision:
                        self.assertEqual(json.loads(archive.read(bundles.DASHBOARD)), {
                            "format": "grova-dashboard-layout", "version": 1, "layout": cards})
            self.assertEqual(manifest["version"], 1)
            zoned = {**status, "schedule_timezone": "UTC", "schedule_timezones": ["UTC", "Asia/Tokyo"]}
            def capture(last):
                return self.run_check(zoned, "--configuration-backup", str(path), "--schedule-timezone",
                                      equipment=equipment, virtual=registry, dashboard=record, after_status=last)
            code, _, error = capture(zoned)
            self.assertEqual(code, 0, error)
            manifest = bundles.verify(path)
            self.assertEqual((manifest["version"], manifest["schedule_timezone"]), (2, "UTC"))
            saved = path.read_bytes()
            self.assertNotEqual(capture({**zoned, "schedule_timezone": "Asia/Tokyo"})[0], 0)
            self.assertEqual(path.read_bytes(), saved)
            changed = {**status, "boot_session_id": "abcdef0123456789"}
            result, _, _ = self.run_check(status, "--configuration-backup", str(path), equipment=equipment,
                                          virtual=registry, dashboard=record, after_status=changed)
            self.assertNotEqual(result, 0)
            self.assertEqual(path.read_bytes(), saved)
            with patch.object(bundles.os, "replace", side_effect=OSError("disk unavailable")):
                result, _, _ = self.run_check(status, "--configuration-backup", str(path), equipment=equipment,
                                              virtual=registry, dashboard=record)
            self.assertNotEqual(result, 0)
            self.assertEqual(path.read_bytes(), saved)
            self.assertEqual(list(path.parent.iterdir()), [path])
            with ZipFile(path) as archive:
                members = {name: archive.read(name) for name in archive.namelist()}
            bad_config = {**equipment["configuration"], "fan_ports": [{"plan": {"slots": [{"private_field": "private"}]}}]}
            bad_equipment = {**equipment, "configuration": bad_config}
            failed, stdout, _ = self.run_check(status, "--configuration-backup", str(path), equipment=bad_equipment,
                                               expect_followup=False)
            self.assertNotEqual(failed, 0)
            self.assertEqual((stdout, path.read_bytes()), ("", saved))
            unexpected = {**registry, "items": [{**VIRTUAL_ITEM, "wifi_password": "private"}]}
            invalid, stdout, _ = self.run_check(status, "--configuration-backup", str(path), equipment=equipment,
                                                virtual=unexpected, expect_followup=False)
            self.assertNotEqual(invalid, 0)
            self.assertEqual((stdout, path.read_bytes()), ("", saved))
            for created in (None, 0, 2**32 - 1, True, -1, 2**32, {"password": "private"}):
                with ZipFile(path, "w") as archive:
                    for name, data in {**members, bundles.EQUIPMENT: json.dumps({**equipment, "created_at_s": created})}.items():
                        archive.writestr(name, data)
                if created is None or (type(created) is int and 0 <= created < 2**32):
                    self.assertEqual(bundles.verify(path), manifest)
                else:
                    with patch.object(preflight, "get_status") as get_status, self.assertRaisesRegex(ValueError, "timestamp"):
                        preflight.preview_configuration(path, "http://unused.test")
                    get_status.assert_not_called()
            for schema in (1, 7, 8, 9, 10, True, None, 0, 11, {"password": "private"}):
                config = {**equipment["configuration"], "schema": schema}
                meta = {**manifest, "equipment_sha256": bundles.json_digest(config)}
                with ZipFile(path, "w") as archive:
                    for name, data in {**members, bundles.MANIFEST: json.dumps(meta),
                                       bundles.EQUIPMENT: json.dumps({**equipment, "configuration": config})}.items():
                        archive.writestr(name, data)
                if type(schema) is int and 1 <= schema <= 10:
                    self.assertEqual(bundles.verify(path), meta)
                else:
                    with self.assertRaisesRegex(ValueError, "schema"):
                        bundles.verify(path)
            # A structurally valid ZIP must still identify a real firmware build.
            with ZipFile(path, "w") as archive:
                for name, data in members.items():
                    if name == bundles.MANIFEST:
                        data = json.dumps(dict(manifest, firmware_elf_sha256="0" * 64))
                    archive.writestr(name, data)
            with patch.object(preflight, "get_status") as fetch:
                with self.assertRaisesRegex(ValueError, "identity"):
                    preflight.preview_configuration(path, "http://unused.test")
                fetch.assert_not_called()
            unknown_cube = {**registry, "controller": "private-zone", "items": []}
            for updates in ({bundles.EQUIPMENT: json.dumps(bad_equipment),
                             bundles.MANIFEST: json.dumps({**manifest, "equipment_sha256": bundles.json_digest(bad_config)})},
                            {bundles.MANIFEST: json.dumps({**manifest, "cube_id": "private-zone",
                                                           "virtual_sensors_sha256": bundles.json_digest(unknown_cube)}),
                             bundles.VIRTUAL: json.dumps(unknown_cube)},
                            {bundles.VIRTUAL: json.dumps(unexpected),
                             bundles.MANIFEST: json.dumps({**manifest, "virtual_sensors_sha256": bundles.json_digest(unexpected)})},
                            {bundles.MANIFEST: json.dumps({**manifest, "schedule_timezone": "Asia/Tokyo"})},
                            {bundles.MANIFEST: json.dumps({**manifest, "schedule_timezone": "unknown"})},
                            {bundles.VIRTUAL: json.dumps({**registry, "next_id": 3})}, {"extra": "unexpected"},
                            {bundles.EQUIPMENT: json.dumps({**equipment, "network": {"password": "private"}})},
                            {bundles.EQUIPMENT: "x" * (bundles.EQUIPMENT_EXPORT_MAX + 1)}):
                with ZipFile(path, "w") as archive:
                    for name, data in {**members, **updates}.items():
                        archive.writestr(name, data)
                with self.assertRaises(ValueError):
                    bundles.verify(path)

    def test_equipment_export_nested_fields_and_bounds(self):
        condition = {"op": "gt", "rule": 0, "value": 24}
        row = {"id": "dev1", "mode": "automatic", "max_daily_runtime_ms": 1000,
               "plan": {"enabled": True, "slots": [{"start_minute": 5, "runtime_ms": 10}],
                        "interval": {"anchor_minute": 20, "every_minutes": 60, "runtime_ms": 10}},
               "automation": {"condition": {"op": "and", "args": [condition, condition]},
                              "rules": [{"source": "SHT4x@ch0/0x44", "signal": "climate.temperature_c", "target": 24,
                                         "curve": [{"input": 25, "percent": 10}]}]}}
        config = {"equipment": [row], "fan_ports": [{"enabled": False, "fan_role": "exhaust"}]}
        bundles.validate_equipment_rows(config)
        for path in (("equipment", 0), ("fan_ports", 0), ("equipment", 0, "plan"),
                     ("equipment", 0, "plan", "slots", 0), ("equipment", 0, "plan", "interval"),
                     ("equipment", 0, "automation"), ("equipment", 0, "automation", "condition", "args", 1),
                     ("equipment", 0, "automation", "rules", 0), ("equipment", 0, "automation", "rules", 0, "curve", 0)):
            changed = json.loads(json.dumps(config))
            item = changed
            for key in path:
                item = item[key]
            item["unexpected"] = "private"
            with self.subTest(path=path), self.assertRaises(ValueError):
                bundles.validate_equipment_rows(changed)
        for invalid in ({"equipment": [{}]*6}, {"fan_ports": [{}]*3},
                        {"equipment": [{"power_voltage": {"private": True}}]},
                        {"equipment": [{"plan": {"slots": [{}]*9}}]},
                        {"fan_ports": [{"automation": {"rules": [{}]*7}}]},
                        {"equipment": [{"automation": {"rules": [{"source": "x", "signal": "y", "curve": [{}]*7}]}}]},
                        {"equipment": [{"automation": {"condition": {"op": "or", "args": [condition]*15}}}]}):
            with self.assertRaises(ValueError):
                bundles.validate_equipment_rows(invalid)

    def test_archive_rules_require_the_source_and_signal_consumed_by_preview(self):
        signal = "climate.temperature_c"
        rule = {"source": "mqtt/room", "signal": signal}
        for group in ("equipment", "fan_ports"):
            config = {"equipment": [], "fan_ports": []}
            rules = [rule]
            config[group].append({"automation": {"rules": rules}})
            bundles.validate_equipment_export({"configuration": config})
            self.assertIn(("room", signal), preflight.mqtt_rule_references(config))
            rules[0] = dict(rule, source="x"*39)
            bundles.validate_equipment_export({"configuration": config})
            for invalid in ({"signal": signal}, {"source": rule["source"]}, dict(rule, signal=""),
                            dict(rule, source=""), dict(rule, source="x"*40), dict(rule, source="\u00e4"*20),
                            dict(rule, source="room\n"), dict(rule, signal=signal+"\x00ignored")):
                rules[0] = invalid
                with self.subTest(group=group, item=invalid), self.assertRaisesRegex(ValueError, "rule"):
                    bundles.validate_equipment_export({"configuration": config})

    def test_equipment_branch_actions(self):
        automation = {"rules": [{"source": "SHT4x@ch0/0x44", "signal": "climate.temperature_c",
                                 "target": 26, "direction": "lower", "band": 1, "hysteresis": 0, "delay_s": 0}],
                      "demand_policy": "branches", "then_percent": 80, "else_percent": 30, "fallback_percent": 0,
                      "condition": {"op": "gt", "rule": 0, "right_target_rule": 0}}

        def check(schema, **changes):
            row = {"enabled": True, "mode": "automatic", "zone": "north", "automation": {**automation, **changes}}
            bundles.validate_equipment_export({"configuration": {"schema": schema, "fan_ports": [row]}})

        check(10)
        with self.assertRaises(ValueError):
            check(9)
        for changes in ({"demand_policy": "highest"}, {"then_percent": 101}, {"else_percent": True},
                        {"then_percent": 30}, {"fallback_percent": -1}, {"condition": None}):
            with self.subTest(changes=changes), self.assertRaises(ValueError):
                check(10, **changes)

    def test_equipment_zone_scope(self):
        for collection in ("equipment", "fan_ports"):
            row = {"zone": "north-1", "mode": "automatic"}
            if collection == "fan_ports":
                row["enabled"] = True
            def check(entry, schema=9):
                bundles.validate_equipment_export({"configuration": {"schema": schema, collection: [entry]}})
            check(row)
            check(dict(row, zone="a" * 48))
            with self.assertRaises(ValueError):
                check(row, 8)
            for value in ("A", "", "x\x00y", "x\n", "a" * 49, 1, False, None, []):
                with self.subTest(value=value), self.assertRaises(ValueError):
                    check(dict(row, zone=value))
            with self.assertRaises(ValueError):
                check(dict(row, mode="manual"))
            if collection == "fan_ports":
                with self.assertRaises(ValueError):
                    check(dict(row, enabled=False))

    def test_source_policy_archives_and_legacy_policy_exports(self):
        sources = ["SHT4x@ch0/0x44", "SHT4x@ch1/0x44"]
        signal = "climate.temperature_c"
        policy = {"sources": sources, "signal": signal, "max_spread": 4, "quorum": 1}
        rule = {"source": sources[0], "signal": signal, "source_policy": policy}
        config = {"schema": 8, "equipment": [], "fan_ports": [{"automation": {"rules": [rule]}}]}
        for schema in (1, 8):
            bundles.validate_equipment_export({"configuration": {**config, "schema": schema}})
        for change in ({"sources": [sources[1], sources[0]]}, {"sources": [sources[0]] * 2},
                       {"sources": [sources[0], {}]}, {"sources": sources + ["a"] * 7},
                       {"max_spread": True}, {"max_spread": float("inf")}, {"quorum": 3},
                       {"signal": "light.lux"}, {"extra": "private"}):
            rule["source_policy"] = {**policy, **change}
            with self.subTest(change=change), self.assertRaises(ValueError):
                bundles.validate_equipment_export({"configuration": config})

    def test_virtual_backup_fields_follow_the_firmware_export_versions(self):
        base = {"format": "grova-virtual-climate", "controller": BOARD.removeprefix("grova-core-"),
                "next_id": 2, "items": [VIRTUAL_ITEM], "version": 1}
        temp = VIRTUAL_ITEM["temperature_source"]
        options = ((2, "margin", {"surface_temperature_source": temp, "surface_signal": "climate.temperature_c",
                                  "dew_point_source_id": 2, "dew_point_signal": "climate.dew_point_c"}),
                   (3, "leaf_vpd", {"mode": "estimated", "offset_k": -2.5}),
                   (3, "leaf_vpd", {"mode": "measured", "temperature_source": temp, "temperature_signal": "climate.temperature_c"}),
                   (7, "leaf_vpd", {"mode": "measured_named_air", "temperature_source": temp,
                                    "temperature_signal": "climate.temperature_c", "vapor_pressure_source_id": 2,
                                    "vapor_pressure_signal": "climate.vapor_pressure_kpa"}),
                   (7, "leaf_vpd", {"mode": "estimated_named_air", "offset_k": -1.5, "vapor_pressure_source_id": 2,
                                    "vapor_pressure_signal": "climate.vapor_pressure_kpa"}),
                   (4, "comparison_reference_id", 2),
                   (5, "co2_comparison", {"source": temp, "reference_source": "SCD41@ch2/0x62"}),
                   (6, "drying_potential", {"pressure_mode": "standard"}),
                   (6, "drying_potential", {"pressure_mode": "measured", "pressure_source": temp, "reference_pressure_source": "BME280@ch1/0x76"}))
        for version, field, option in options:
            with self.subTest(version=version, option=option):
                item = {**VIRTUAL_ITEM, field: option}
                reference = {**VIRTUAL_ITEM, "id": 2, "source": "virtual/001122AABBCC/2", "name": "reference"}
                if field == "drying_potential":
                    item["comparison_reference_id"] = 2
                record = {**base, "version": version, "next_id": 3, "items": [item, reference]}
                self.assertEqual(bundles.virtual_sensor_digest(record, BOARD), bundles.json_digest(record))
                with self.assertRaises(ValueError):
                    bundles.virtual_sensor_digest({**record, "version": version - 1}, BOARD)
                extra = {**option, "password": "private"} if isinstance(option, dict) else {"password": "private"}
                with self.assertRaises(ValueError):
                    bundles.virtual_sensor_digest({**record, "items": [{**item, field: extra}, reference]}, BOARD)
        token = {**VIRTUAL_ITEM, "token_low": 15, "source": "virtual/000000000000000F/1"}
        self.assertTrue(bundles.virtual_sensor_digest({**base, "items": [token]}, BOARD))
        for record in ({**base, "password": "private"}, {**base, "items": [VIRTUAL_ITEM] * 9},
                       {**base, "items": [VIRTUAL_ITEM, VIRTUAL_ITEM]},
                       *({**base, "items": [{**VIRTUAL_ITEM, **change}]} for change in
                         ({"token_low": True}, {"source": "virtual/other/1"}, {"token_low": 1},
                          {"name": {"password": "private"}}, {"name": "Ã¼" * 20}, {"password": "private"}))):
            with self.assertRaises(ValueError):
                bundles.virtual_sensor_digest(record, BOARD)

    def test_archive_virtual_sensor_dependencies_follow_founder_registry_limits(self):
        def sensor(identity, **options):
            return {**VIRTUAL_ITEM, "id": identity, "source": f"virtual/001122AABBCC/{identity}",
                    "name": f"zone {identity}", **options}

        def margin(identity):
            return {"surface_temperature_source": VIRTUAL_ITEM["temperature_source"], "surface_signal": "climate.temperature_c",
                    "dew_point_source_id": identity, "dew_point_signal": "climate.dew_point_c"}

        def verify(*items):
            record = {"format": "grova-virtual-climate", "version": 6, "controller": "001122AABBCC",
                      "next_id": 5, "items": list(items)}
            return bundles.virtual_sensor_digest(record, BOARD)

        self.assertTrue(verify(sensor(1, margin=margin(2)), sensor(2, margin=margin(3)), sensor(3)))
        self.assertTrue(verify(sensor(1, comparison_reference_id=2), sensor(2, comparison_reference_id=1)))
        for items in ([sensor(1), sensor(2, name="zone 1")], [sensor(1, comparison_reference_id=1)],
                      [sensor(1, comparison_reference_id=2)], [sensor(1, drying_potential={"pressure_mode": "standard"})],
                      [sensor(1, margin=margin(2))], [sensor(1, margin=margin(2)), sensor(2, margin=margin(1))],
                      [sensor(i, margin=margin(i + 1)) for i in (1, 2, 3)] + [sensor(4)]):
            with self.subTest(items=items), self.assertRaises(ValueError):
                verify(*items)
        named = VIRTUAL_ITEM["source"]
        for options in ({"margin": {**margin(2), "surface_temperature_source": named}},
                        {"leaf_vpd": {"mode": "measured", "temperature_signal": "climate.temperature_c", "temperature_source": named}},
                        {"co2_comparison": {"source": named, "reference_source": VIRTUAL_ITEM["temperature_source"]}},
                        {"co2_comparison": dict.fromkeys(("source", "reference_source"), VIRTUAL_ITEM["temperature_source"])},
                        {"drying_potential": {"pressure_mode": "measured", "pressure_source": named,
                                              "reference_pressure_source": VIRTUAL_ITEM["humidity_source"]}}):
            with self.subTest(options=options), self.assertRaises(ValueError):
                verify(sensor(1, comparison_reference_id=2, **options), sensor(2))

    def test_virtual_snapshot_is_pinned_and_compared_without_exposing_content(self):
        expected = {"settings_ok": True, "revision": 4}
        status = {**STATUS, "virtual_sensors": expected, "boot_session_id": "1234567890abcdef"}
        virtual = {"format": "grova-virtual-climate", "version": 1,
                   "controller": BOARD.removeprefix("grova-core-"), "next_id": 2,
                   "items": [VIRTUAL_ITEM]}
        equipment = {"format": "grova-core-equipment", "version": 1, "hardware_profile": "grova_founder_s3",
                     "firmware_version": STATUS["firmware_version"],
                     "configuration": {"revision": 0, "equipment": [], "fan_ports": []}}
        result, stdout, stderr = self.run_check(
            status, "--virtual-sensors", "--equipment", virtual=virtual, equipment=equipment)
        self.assertEqual(result, 0, stderr)
        self.assertNotIn("private-zone", stdout)
        receipt = json.loads(stdout)
        self.assertEqual(receipt["virtual_sensors_revision"], 4)
        digest = receipt["virtual_sensors_sha256"]
        self.assertIn("equipment_sha256", receipt)
        reordered = dict(reversed(list(virtual.items())))
        result, _, stderr = self.run_check(
            status, "--expect-virtual-sensors-sha256", digest.upper(), virtual=reordered)
        self.assertEqual(result, 0, stderr)
        for backup, message in (
            ({**virtual, "items": []}, "Virtual sensor configuration SHA-256 does not match"),
            ({**virtual, "controller": "AAAAAAAAAAAA"}, "virtual sensor export for this Founder"),
        ):
            result, stdout, stderr = self.run_check(
                status, "--expect-virtual-sensors-sha256", digest, virtual=backup, expect_followup=False)
            self.assertEqual((result, stdout), (2, ""))
            self.assertIn(message, stderr)
        for change in ({"revision": 5}, {"settings_ok": False}):
            result, stdout, _ = self.run_check(
                status, "--virtual-sensors", virtual=virtual,
                after_status={**status, "virtual_sensors": {**expected, **change}})
            self.assertEqual((result, stdout), (2, ""))

    def test_matches_slot_and_explicit_accepted_boot(self):
        ota = {"running_slot": "ota_1", "state": "valid", "acceptance": "accepted",
               "extra": "do-not-print"}
        status = {**STATUS, "firmware_ota": ota}
        result, stdout, stderr = self.run_check(
            status, "--expect-slot", "ota_1", "--require-accepted", "--expect-elf-sha256", ELF_SHA256)
        self.assertEqual(result, 0, stderr)
        self.assertEqual(json.loads(stdout)["firmware_ota"], {
            "running_slot": "ota_1", "state": "valid", "acceptance": "accepted",
        })

    def test_can_check_slot_without_first_boot_acceptance(self):
        status = {**STATUS, "firmware_ota": {"running_slot": "ota_0", "state": "valid"}}
        result, stdout, stderr = self.run_check(status, "--expect-slot", "ota_0")
        self.assertEqual(result, 0, stderr)
        self.assertEqual(json.loads(stdout)["firmware_ota"], {"running_slot": "ota_0"})

        result, stdout, stderr = self.run_check(status, "--require-accepted")
        self.assertEqual(result, 2)
        self.assertEqual(stdout, "")
        self.assertIn("has not reported OTA acceptance", stderr)

    def test_later_boot_checks_sdk_state_without_claiming_acceptance(self):
        ota = {"running_slot": "ota_0", "state": "valid"}
        status = dict(STATUS, firmware_ota=ota)
        for accepted in (False, True):
            observed = dict(ota, acceptance="accepted") if accepted else ota
            code, out, err = self.run_check(dict(status, firmware_ota=observed), "--require-valid-slot")
            self.assertEqual(code, 0, err)
            self.assertEqual(json.loads(out)["firmware_ota"], observed if accepted else dict(ota, sdk_only=True))
        for change in (None, {}, dict(ota, running_slot="factory"), dict(ota, state="pending_verify"),
                       dict(ota, acceptance=None), dict(ota, acceptance="pending"), dict(ota, acceptance="safety_failed")):
            with self.subTest(change=change):
                code, out, _ = self.run_check(dict(status, firmware_ota=change), "--require-valid-slot")
                self.assertEqual((code, out), (2, ""))
        code, out, _ = self.run_check(status, "--require-accepted", "--require-valid-slot")
        self.assertEqual((code, out), (2, ""))

    def test_live_slot_cannot_supply_receipt_only_marker(self):
        ota = {"running_slot": "ota_0", "state": "valid", "sdk_only": True}
        for flag in ("--require-accepted", "--require-valid-slot"):
            status = dict(STATUS, firmware_ota=dict(ota, acceptance="accepted"))
            code, out, error = self.run_check(status, flag)
            self.assertEqual((code, out), (2, ""))
            self.assertIn("sdk_only", error)
        code, out, _ = self.run_check(dict(STATUS, firmware_ota=ota), "--require-valid-slot")
        self.assertEqual((code, out), (2, ""))

    def test_sdk_slot_evidence_must_survive_equipment_read(self):
        ota = {"running_slot": "ota_0", "state": "valid"}
        status = dict(STATUS, firmware_ota=ota)
        backup = {"format": "grova-core-equipment", "version": 1,
                  "hardware_profile": "grova_founder_s3", "firmware_version": STATUS["firmware_version"],
                  "configuration": {"revision": 0, "equipment": [], "fan_ports": []}}
        for change in (dict(ota, state="pending_verify"), dict(ota, acceptance="accepted"),
                       dict(ota, acceptance="safety_failed"), dict(ota, running_slot="ota_1")):
            with self.subTest(change=change):
                rc, out, _ = self.run_check(status, "--equipment", "--require-valid-slot",
                                             equipment=backup, after_status=dict(status, firmware_ota=change))
                self.assertEqual((rc, out), (2, ""))

    def test_strict_postflight_rejects_missing_or_mismatched_boot_evidence(self):
        accepted = {"running_slot": "ota_1", "state": "valid", "acceptance": "accepted"}
        for status, message in (
            (STATUS, "slot unavailable or invalid"),
            ({**STATUS, "firmware_ota": []}, "slot unavailable or invalid"),
            ({**STATUS, "firmware_ota": {**accepted, "running_slot": "factory"}}, "slot unavailable or invalid"),
            ({**STATUS, "firmware_ota": {**accepted, "running_slot": "ota_0"}}, "slot does not match"),
            ({**STATUS, "firmware_ota": {**accepted, "state": "pending_verify"}}, "boot state is not valid"),
            ({**STATUS, "firmware_ota": {**accepted, "acceptance": "pending"}}, "has not reported OTA acceptance"),
            ({**STATUS, "firmware_ota": {**accepted, "acceptance": "safety_failed"}}, "has not reported OTA acceptance"),
        ):
            with self.subTest(status=status.get("firmware_ota")):
                result, stdout, stderr = self.run_check(
                    status, "--expect-slot", "ota_1", "--require-accepted")
                self.assertEqual(result, 2)
                self.assertEqual(stdout, "")
                self.assertIn(message, stderr)

    def test_rejects_unsupported_slot_before_contacting_board(self):
        result, stdout, stderr = self.run_check(
            STATUS, "--expect-slot", "factory", expect_request=False)
        self.assertEqual(result, 2)
        self.assertEqual(stdout, "")
        self.assertIn("invalid choice", stderr)

    def test_rejects_http_redirect(self):
        result, stdout, stderr = self.run_check(STATUS, http_status=302)
        self.assertEqual(result, 2)
        self.assertEqual(stdout, "")
        self.assertIn("Status returned HTTP 302", stderr)


if __name__ == "__main__":
    unittest.main()
