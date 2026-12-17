"""Compare saved local Founder status snapshots without contacting a controller."""

from firmware_image import (SHA256_SIZE, read_ota_image, running_image_evidence,
                            valid_elf_fingerprint, validate_chip_revision, verify_ota_image_data)
from record_soak import BOOT_SESSION_HEX, FOUNDER_PROFILE, STATUS_MAX_BODY, UINT32_MAX, parse_controller_json


def read_status(path):
    with path.open("rb") as source:
        raw = source.read(STATUS_MAX_BODY + 1)
    if len(raw) > STATUS_MAX_BODY:
        raise ValueError("Oversized local status file")
    return parse_controller_json(raw.decode("utf-8-sig"))


def check_usage_totals(starts, on_ms):
    """Check cumulative totals, never deltas of a possibly active interval."""
    if starts == 0 and on_ms > 0:
        raise ValueError("Commanded on-time without a start in this boot")


def fixture_identity(status):
    # Legacy extracts may omit these fields. When present on either side
    # require valid, identical values before comparing the two snapshots.
    fields = running_image_evidence(status)
    for key in ("hardware_profile", "firmware_build_env"):
        if key in status:
            if status[key] != FOUNDER_PROFILE:
                raise ValueError(f"Expected Founder S3 {key}")
            fields[key] = status[key]
    if "chip_revision" in status:
        fields["chip_revision"] = validate_chip_revision(status["chip_revision"])
    if "equipment_revision" in status:
        revision = status["equipment_revision"]
        if type(revision) is not int or not 0 <= revision <= UINT32_MAX:
            raise ValueError("Invalid equipment revision")
        fields["equipment_revision"] = revision
    if "firmware_ota" in status:
        ota = status["firmware_ota"]
        if not isinstance(ota, dict) or ota.get("running_slot") not in ("ota_0", "ota_1"):
            raise ValueError("Invalid running OTA slot")
        fields["running_slot"] = ota["running_slot"]
    return fields


def paired_identity(before, after, *, application=None):
    if not all(isinstance(status, dict) for status in (before, after)):
        raise ValueError("Expected two local status objects")
    identity = {k: before.get(k) for k in ("cube_id", "firmware_version", "firmware_elf_sha256", "boot_session_id")}
    if not all(isinstance(v, str) and v.strip() and after.get(k) == v for k, v in identity.items()):
        raise ValueError("Board, firmware, ELF or boot identity missing or changed")
    if not valid_elf_fingerprint(identity["firmware_elf_sha256"]) or not BOOT_SESSION_HEX.fullmatch(identity["boot_session_id"]):
        raise ValueError("Invalid ELF or boot identifier")
    times = [s.get("uptime_s") for s in (before, after)]
    if any(type(t) is not int or not 0 <= t <= UINT32_MAX for t in times) or times[1] < times[0]:
        raise ValueError("Missing or reversed uptime")
    fixture = fixture_identity(before)
    if fixture != fixture_identity(after):
        raise ValueError("Founder hardware, build, running image, equipment revision or OTA slot missing or changed")
    identity.update(fixture, uptime_s=times)
    if application is not None:
        if not {"hardware_profile", "firmware_build_env", "running_slot", "chip_revision",
                "equipment_revision"} <= fixture.keys():
            raise ValueError("Application check requires the complete Founder hardware and configuration context")
        data = read_ota_image(application)
        image = verify_ota_image_data(data, "selected.bin", chip_revision=identity["chip_revision"])
        running_image_evidence(identity, expected=data[-SHA256_SIZE:].hex(), required=True)
        if (image.get("firmware_version") != identity["firmware_version"] or
                image["firmware_elf_sha256"] != identity["firmware_elf_sha256"].lower()):
            raise ValueError("Selected application differs from the running firmware or ELF")
        identity["application_sha256"] = image["application_sha256"]
    return identity
