"""Check a paused Founder bench controller around an OTA update."""

import argparse
import hashlib
from http.client import HTTPConnection, HTTPException, HTTPSConnection
import json
from pathlib import Path
import re
import time
from urllib.parse import urlsplit

from firmware_image import verify_ota_image
from record_soak import (BOOT_SESSION_HEX, OTA_SLOTS, SHA256_HEX, STATUS_MAX_BODY, STATUS_PATH,
                         FOUNDER_ANALOG_OUTPUT_IDS, ResponseBodyError, bounded_chunks, exact_zero_readings,
                         parse_controller_json, reported_analog_setpoints, reports_all_outputs_off)


EQUIPMENT_PATH = "/api/v1/configuration"
VIRTUAL_SENSORS_PATH = "/api/v1/virtual-sensors/configuration"
DASHBOARD_LAYOUT_PATH = "/api/v1/dashboard/layout"
BACKUP_MAX_BYTES = 16 * 1024
DASHBOARD_LAYOUT_MAX_BYTES = 8 * 1024
FOUNDER_PROFILE = "grova_founder_s3"
OTA_ERRORS = ("AUTH", "BEGIN", "CONNECT", "RECEIVE", "END", "UNKNOWN")


def request_json(origin, path, max_bytes=STATUS_MAX_BODY):
    url = urlsplit(origin)
    if (url.scheme not in ("http", "https") or not url.hostname or
            url.username is not None or url.password is not None or
            url.path not in ("", "/") or url.query or url.fragment):
        raise ValueError("Provide the HTTP origin of the intended controller")

    connection_type = HTTPSConnection if url.scheme == "https" else HTTPConnection
    connection = connection_type(url.hostname, url.port, timeout=5)
    source = {STATUS_PATH: "Status", EQUIPMENT_PATH: "Equipment export",
              VIRTUAL_SENSORS_PATH: "Virtual sensor export", DASHBOARD_LAYOUT_PATH: "Dashboard layout"}[path]
    started = time.monotonic()
    try:
        connection.request("GET", path)
        with connection.getresponse() as response:
            if response.status != 200:
                raise ValueError(f"{source} returned HTTP {response.status}")
            try:
                body = b"".join(bounded_chunks(response, max_bytes, started))
            except ResponseBodyError as error:
                if str(error) == "body_limit":
                    raise ValueError(f"{source} exceeds {max_bytes // 1024} KiB") from error
                raise ValueError(f"{source} response failed: {error}") from error
            return parse_controller_json(body.decode("utf-8"))
    finally:
        connection.close()


def get_status(origin):
    return request_json(origin, STATUS_PATH)


def equipment_digest(backup, revision, firmware_version):
    if (not isinstance(backup, dict) or backup.get("format") != "grova-core-equipment" or
            type(backup.get("version")) is not int or backup["version"] != 1 or
            backup.get("hardware_profile") != FOUNDER_PROFILE or
            backup.get("firmware_version") != firmware_version):
        raise ValueError("Expected the equipment export for the reported Founder build")
    configuration = backup.get("configuration")
    if (not isinstance(configuration, dict) or
            not isinstance(configuration.get("equipment"), list) or
            not isinstance(configuration.get("fan_ports"), list)):
        raise ValueError("Equipment export has no valid configuration payload")
    reported_revision = configuration.get("revision")
    if type(reported_revision) is not int or reported_revision != revision:
        raise ValueError("Equipment export revision does not match status")
    return json_digest(configuration)


def json_digest(document):
    canonical = json.dumps(document, sort_keys=True, separators=(",", ":"), allow_nan=False)
    return hashlib.sha256(canonical.encode("utf-8")).hexdigest()


def virtual_sensor_digest(backup, board_id):
    if (not isinstance(backup, dict) or backup.get("format") != "grova-virtual-climate" or
            type(backup.get("version")) is not int or not 1 <= backup["version"] <= 6 or
            backup.get("controller") != board_id.removeprefix("grova-core-") or
            type(backup.get("next_id")) is not int or not 0 < backup["next_id"] < 2**32 or
            not isinstance(backup.get("items"), list)):
        raise ValueError("Expected the virtual sensor export for this Founder controller")
    return json_digest(backup)


DASHBOARD_IDENTIFIER = re.compile(r"[A-Za-z0-9._@/|-]+")


def valid_dashboard_identifier(value, width):
    return isinstance(value, str) and 0 < len(value) <= width and DASHBOARD_IDENTIFIER.fullmatch(value) is not None


def dashboard_layout_digest(record):
    if (not isinstance(record, dict) or set(record) != {"version", "revision", "layout"} or
            type(record["version"]) is not int or record["version"] != 1 or
            type(record["revision"]) is not int or not 0 <= record["revision"] < 2**32):
        raise ValueError("Expected a versioned Founder dashboard layout")
    layout = record["layout"]
    if record["revision"] == 0:
        if layout is not None:
            raise ValueError("An unset dashboard layout must have a null layout")
    else:
        cards = {"hidden": 64, "order": 512, "wide": 512, "sourceCards": 512}
        if (not isinstance(layout, dict) or set(layout) != {*cards, "sources"} or
                any(not isinstance(layout[key], list) or len(layout[key]) > limit or
                    any(not valid_dashboard_identifier(card, 100) for card in layout[key])
                    for key, limit in cards.items()) or
                not isinstance(layout["sources"], list) or len(layout["sources"]) > 64 or
                any(not isinstance(pair, list) or len(pair) != 2 or
                    any(not valid_dashboard_identifier(value, 80) for value in pair) for pair in layout["sources"])):
            raise ValueError("Invalid saved Founder dashboard layout")
    return json_digest(record)


def check_status(status, board_id, revision, expected_elf, *, expected_slot=None,
                 expected_boot_session=None, previous_boot_session=None, require_accepted=False,
                 require_healthy=False, require_virtual_settings=False, expected_ota_error=None,
                 after_ota_failure_count=None, require_zero_analog_setpoints=False):
    if not isinstance(status, dict):
        raise ValueError("Expected a status object")
    if status.get("cube_id") != board_id:
        raise ValueError("Board ID does not match")
    if (status.get("hardware_profile") != FOUNDER_PROFILE or
            status.get("firmware_build_env") != FOUNDER_PROFILE):
        raise ValueError("Expected the Founder S3 hardware profile and build environment")
    if status.get("ota_ready") is not True:
        raise ValueError("Controller is not ready for OTA")
    if require_healthy and (status.get("healthy") is not True or status.get("settings_ok") is not True):
        raise ValueError("Controller must report healthy operation and valid settings")
    rest = status.get("rest_mode")
    if not isinstance(rest, dict) or rest.get("enabled") is not True or not reports_all_outputs_off(status):
        raise ValueError("Expected Pause and seven reported zero outputs")
    actual_revision = status.get("equipment_revision")
    if type(actual_revision) is not int or actual_revision != revision:
        raise ValueError("Equipment revision does not match")
    version = status.get("firmware_version")
    if not isinstance(version, str) or not version.strip():
        raise ValueError("Firmware version unavailable")
    fingerprint = status.get("firmware_elf_sha256")
    if "firmware_elf_sha256" in status:
        if not isinstance(fingerprint, str) or not SHA256_HEX.fullmatch(fingerprint):
            raise ValueError("Invalid firmware ELF SHA-256")
        fingerprint = fingerprint.lower()
    if expected_elf is not None and fingerprint != expected_elf:
        raise ValueError("Firmware ELF SHA-256 does not match")
    boot_session = status.get("boot_session_id")
    if "boot_session_id" in status and (not isinstance(boot_session, str) or
                                        not BOOT_SESSION_HEX.fullmatch(boot_session)):
        raise ValueError("Invalid boot session ID")
    if expected_boot_session is not None and expected_boot_session != boot_session:
        raise ValueError("Boot session ID does not match")
    if previous_boot_session is not None:
        if boot_session is None:
            raise ValueError("Boot session ID unavailable to prove a new boot")
        if boot_session == previous_boot_session:
            raise ValueError("Controller is still in the preflight boot session")
    report = {
        "cube_id": board_id,
        "hardware_profile": FOUNDER_PROFILE,
        "firmware_version": version,
        "firmware_elf_sha256": fingerprint,
        "equipment_revision": revision,
        "ota_ready": True,
        "paused": True,
        "all_outputs_off": True,
    }
    if require_zero_analog_setpoints:
        setpoints = reported_analog_setpoints(status)
        if not exact_zero_readings(setpoints, FOUNDER_ANALOG_OUTPUT_IDS):
            raise ValueError("Expected zero setpoints for both analog outputs")
        report["analog_setpoints_v"] = setpoints
    if boot_session is not None:
        report["boot_session_id"] = boot_session
    if require_healthy:
        report.update(healthy=True, settings_ok=True)
    error = status.get("ota_last_error")
    if expected_ota_error is not None and error != expected_ota_error:
        raise ValueError("Last OTA error does not match the expected phase")
    if error in OTA_ERRORS:
        report["ota_last_error"] = error
    failures = status.get("ota_failure_count")
    valid_failures = type(failures) is int and 0 <= failures < 2**32
    if after_ota_failure_count is not None and (not valid_failures or failures <= after_ota_failure_count):
        raise ValueError("OTA failure count did not increase")
    if valid_failures:
        report["ota_failure_count"] = failures
    if require_virtual_settings:
        virtual = status.get("virtual_sensors")
        virtual_revision = virtual.get("revision") if isinstance(virtual, dict) else None
        if (type(virtual_revision) is not int or not 0 <= virtual_revision < 2**32 or
                virtual.get("settings_ok") is not True):
            raise ValueError("Valid virtual sensor settings and revision are required")
        report["virtual_sensors_revision"] = virtual_revision
    ota = status.get("firmware_ota")
    slot = ota.get("running_slot") if isinstance(ota, dict) else None
    if slot in OTA_SLOTS:
        if expected_slot is not None and slot != expected_slot:
            raise ValueError(f"Running OTA slot does not match: expected {expected_slot}, got {slot}")
        boot = {"running_slot": slot}
        if require_accepted:
            if ota.get("acceptance") != "accepted":
                raise ValueError("Running application has not reported OTA acceptance")
            if ota.get("state") != "valid":
                raise ValueError("SDK OTA boot state is not valid")
            boot.update(state=ota["state"], acceptance=ota["acceptance"])
        report["firmware_ota"] = boot
    elif expected_slot is not None or require_accepted:
        raise ValueError("Running OTA slot unavailable or invalid")
    return report


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("origin", help="Controller HTTP origin")
    parser.add_argument("--board-id", required=True, help="Expected board ID")
    parser.add_argument("--revision", type=int, required=True, help="Expected equipment revision")
    expected_build = parser.add_mutually_exclusive_group()
    expected_build.add_argument("--expect-elf-sha256", help="Expected running ELF fingerprint after OTA")
    expected_build.add_argument("--application", type=Path, help="Verify this image and match its ELF fingerprint after OTA")
    parser.add_argument("--expect-slot", choices=OTA_SLOTS, help="Expected running OTA slot")
    boot_session = parser.add_mutually_exclusive_group()
    boot_session.add_argument("--expect-boot-session", help="Expected running boot session ID from status")
    boot_session.add_argument("--previous-boot-session", help="Require a new boot ID relative to the preflight")
    parser.add_argument("--require-zero-analog-setpoints", action="store_true",
                        help="Verify both analog ports report zero volts in every status check")
    parser.add_argument("--require-healthy", action="store_true",
                        help="Require healthy operation and valid settings in status")
    parser.add_argument("--require-accepted", action="store_true",
                        help="Require application acceptance and valid SDK boot state")
    parser.add_argument("--expect-ota-error", choices=OTA_ERRORS, help="Require the reported last OTA error phase")
    parser.add_argument("--after-ota-failure-count", type=int, metavar="COUNT",
                        help="Require more OTA failures than in the preflight of the same boot")
    equipment = parser.add_mutually_exclusive_group()
    equipment.add_argument("--equipment", action="store_true", help="Read and hash the equipment export")
    equipment.add_argument("--expect-equipment-sha256", help="Compare the equipment export to a prior check")
    equipment.add_argument("--expect-equipment-content-sha256",
                           help="Compare restored settings after a revision change, checking the current revision separately")
    virtual = parser.add_mutually_exclusive_group()
    virtual.add_argument("--virtual-sensors", action="store_true", help="Read and hash the named virtual sensor export")
    virtual.add_argument("--expect-virtual-sensors-sha256", help="Compare the virtual sensor export to a prior check")
    dashboard = parser.add_mutually_exclusive_group()
    dashboard.add_argument("--dashboard-layout", action="store_true", help="Read and hash the shared dashboard layout")
    dashboard.add_argument("--expect-dashboard-layout-sha256", help="Compare the shared dashboard layout to a prior check")
    args = parser.parse_args()
    if not args.board_id.strip():
        parser.error("--board-id must be nonempty")
    if not 0 <= args.revision < 2**32:
        parser.error("--revision must be an unsigned 32-bit integer")
    if args.after_ota_failure_count is not None and (
            not args.expect_boot_session or not 0 <= args.after_ota_failure_count < 2**32 - 1):
        parser.error("--after-ota-failure-count requires --expect-boot-session and a count below saturation")
    for option, session_id in (("--expect-boot-session", args.expect_boot_session),
                               ("--previous-boot-session", args.previous_boot_session)):
        if session_id is not None and not BOOT_SESSION_HEX.fullmatch(session_id):
            parser.error(f"{option} must be 16 lowercase hexadecimal digits")
    expected_elf = args.expect_elf_sha256
    if expected_elf is not None:
        if not SHA256_HEX.fullmatch(expected_elf):
            parser.error("--expect-elf-sha256 must be 64 hexadecimal digits")
        expected_elf = expected_elf.lower()
    expected_equipment = args.expect_equipment_sha256
    if expected_equipment is not None:
        if not SHA256_HEX.fullmatch(expected_equipment):
            parser.error("--expect-equipment-sha256 must be 64 hexadecimal digits")
        expected_equipment = expected_equipment.lower()
    expected_content = args.expect_equipment_content_sha256
    if expected_content is not None:
        if not SHA256_HEX.fullmatch(expected_content):
            parser.error("--expect-equipment-content-sha256 must be 64 hexadecimal digits")
        expected_content = expected_content.lower()
    expected_virtual = args.expect_virtual_sensors_sha256
    if expected_virtual is not None:
        if not SHA256_HEX.fullmatch(expected_virtual):
            parser.error("--expect-virtual-sensors-sha256 must be 64 hexadecimal digits")
        expected_virtual = expected_virtual.lower()
    expected_dashboard = args.expect_dashboard_layout_sha256
    if expected_dashboard is not None:
        if not SHA256_HEX.fullmatch(expected_dashboard):
            parser.error("--expect-dashboard-layout-sha256 must be 64 hexadecimal digits")
        expected_dashboard = expected_dashboard.lower()
    read_virtual = args.virtual_sensors or expected_virtual is not None
    try:
        application = verify_ota_image(args.application) if args.application else None
        if application:
            expected_elf = application["firmware_elf_sha256"]
        embedded_version = application.get("firmware_version") if application else None

        def checkpoint():
            status = check_status(get_status(args.origin), args.board_id, args.revision, expected_elf,
                                  expected_slot=args.expect_slot, expected_boot_session=args.expect_boot_session,
                                  previous_boot_session=args.previous_boot_session,
                                  require_accepted=args.require_accepted, require_healthy=args.require_healthy,
                                  require_virtual_settings=read_virtual, expected_ota_error=args.expect_ota_error,
                                  after_ota_failure_count=args.after_ota_failure_count,
                                  require_zero_analog_setpoints=args.require_zero_analog_setpoints)
            if embedded_version is not None and status["firmware_version"] != embedded_version:
                raise ValueError("Running firmware version does not match the OTA image")
            return status

        report = checkpoint()
        digests = {}
        if args.equipment or expected_equipment or expected_content:
            backup = request_json(args.origin, EQUIPMENT_PATH, BACKUP_MAX_BYTES)
            digest = equipment_digest(backup, args.revision, report["firmware_version"])
            if expected_equipment and digest != expected_equipment:
                raise ValueError("Equipment configuration SHA-256 does not match")
            content = {key: value for key, value in backup["configuration"].items() if key != "revision"}
            content_digest = json_digest(content)
            if expected_content and content_digest != expected_content:
                raise ValueError("Restored equipment content SHA-256 does not match")
            digests.update(equipment_sha256=digest, equipment_content_sha256=content_digest)
        if read_virtual:
            backup = request_json(args.origin, VIRTUAL_SENSORS_PATH, BACKUP_MAX_BYTES)
            digest = virtual_sensor_digest(backup, args.board_id)
            if expected_virtual and digest != expected_virtual:
                raise ValueError("Virtual sensor configuration SHA-256 does not match")
            digests["virtual_sensors_sha256"] = digest
        if args.dashboard_layout or expected_dashboard:
            layout = request_json(args.origin, DASHBOARD_LAYOUT_PATH, DASHBOARD_LAYOUT_MAX_BYTES)
            digest = dashboard_layout_digest(layout)
            if expected_dashboard and digest != expected_dashboard:
                raise ValueError("Dashboard layout SHA-256 does not match")
            digests.update(dashboard_layout_revision=layout["revision"], dashboard_layout_sha256=digest)
        if digests and checkpoint() != report:
            raise ValueError("Controller identity, configuration or boot session changed while reading the exports")
        report.update(digests)
        if application:
            report["application_sha256"] = application["application_sha256"]
    except (ValueError, OSError, HTTPException) as error:
        parser.error(str(error))
    print(json.dumps(report, indent=2))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
