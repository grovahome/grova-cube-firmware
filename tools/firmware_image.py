"""Verify a standalone, unsigned Founder S3 OTA application image offline."""

import argparse
import hashlib
import json
from pathlib import Path
import re
from stat import S_ISREG
import struct


ESP32S3_IMAGE_CHIP_ID = 9
# Founder SDK esp32s3/soc/soc.h and soc_memory_types.h. The upper IRAM
# window aliases the start of DRAM at the same offset within shared RAM.
S3_IRAM = (0x40370000, 0x403E0000)
S3_DRAM = (0x3FC88000, 0x3FD00000)
S3_DIRAM_IRAM_LOW = 0x40378000
S3_RTC_RAM = (0x600FE000, 0x60100000)
S3_IROM = (0x42000000, 0x44000000)
S3_CODE_RANGES = (S3_IRAM, S3_IROM, S3_RTC_RAM)
S3_FLASH_RANGES = ((0x3C000000, 0x3E000000), S3_IROM)
S3_LOAD_RANGES = (*S3_FLASH_RANGES, S3_IRAM, S3_DRAM, S3_RTC_RAM, (0x50000000, 0x50002000))
S3_PAGE_BYTES = 65536
IMAGE_HEADER_SIZE = 24
SEGMENT_HEADER = struct.Struct("<II")
# Both application slots in the pinned default_16MB.csv have this size.
FOUNDER_OTA_SLOT_BYTES = 0x640000
APP_DESCRIPTOR_MAGIC = b"\x32\x54\xcd\xab"
APP_DESCRIPTOR_SIZE = 256
APP_DESCRIPTOR_ELF_OFFSET = 144
SHA256_SIZE = hashlib.sha256().digest_size
FOUNDER_VERSION_PREFIX = b"\x1eGROVA-FOUNDER-S3:"
PLAN_LEDGER_TAG = b"GROVA-PLAN:3\x00"
PUBLISHER_TAG = b"GROVA-OTA:1:"
# The paired profile embeds the exact TraditionalOpenSSL PEM from founder_https.
# A TLS library can contain the delimiters by themselves, without any key.
DEVICE_KEY_PEM = re.compile(rb"-----BEGIN EC PRIVATE KEY-----\r?\n[A-Za-z0-9+/=\r\n]+-----END EC PRIVATE KEY-----")
OTA_SIGNATURE_BYTES = 64
FOUNDER_VERSION = re.compile(rb"[A-Za-z0-9][A-Za-z0-9_.-]{0,30}\x00")


def parse_application_digest(value):
    if not isinstance(value, str) or not re.fullmatch(r"[0-9a-fA-F]{64}", value):
        raise ValueError("Expected a 64-digit hexadecimal application SHA-256")
    if value == "0" * 64:
        raise ValueError("Missing application SHA-256 (all zeros)")
    return value.lower()


def valid_elf_fingerprint(value):
    # A zero descriptor means no ELF identity is available.
    return isinstance(value, str) and value != "0" * 64 and bool(re.fullmatch(r"[0-9a-fA-F]{64}", value))


def publisher_evidence(record, *, application=None):
    """Bind a reported public pin to the local standalone application when supplied."""
    field = "ota_publisher_ed25519"
    pin = record.get(field)
    if field in record and (not isinstance(pin, str) or not re.fullmatch(r"[0-9a-f]{64}", pin)
                            or pin == "0" * 64):
        raise ValueError("Invalid OTA publisher key")
    if application is not None and application.get(field) != pin:
        raise ValueError("Reported OTA publisher differs from the application")
    return {field: pin} if pin else {}


def transfer_size(receiver, candidate):
    # The running controller determines the wire format. A developer
    # controller can receive the standalone image of a signed build.
    size = candidate["application_bytes"]
    if publisher_evidence(receiver):
        publisher_evidence(receiver, application=candidate)
        size += OTA_SIGNATURE_BYTES
    if size > FOUNDER_OTA_SLOT_BYTES:
        raise ValueError("OTA candidate transfer exceeds the Founder S3 slot")
    return size


def running_image_evidence(record, *, expected=None, required=False):
    """Only report observed app content, distinct from the host file and the ELF."""
    if "firmware_image_sha256" not in record:
        if required:
            raise ValueError("Missing running image SHA-256")
        return {}
    digest = record["firmware_image_sha256"]
    if not valid_elf_fingerprint(digest):
        raise ValueError("Invalid running image SHA-256")
    if expected is not None and digest.lower() != expected:
        raise ValueError("The running image SHA-256 differs from the verified application")
    return {"firmware_image_sha256": digest.lower()}


def validate_chip_revision(value):
    if type(value) is not int or not 0 <= value < 65535:
        raise ValueError("Expected an ESP32-S3 chip revision encoded as major * 100 + minor")
    return value


def pause_evidence(status, *, require_healthy=False):
    # A temporary interlock can park every output while a stored Run can still resume.
    # Keep missing legacy fields absent so that a receipt never invents evidence.
    checks = status.get("settings_checks", {})
    if not isinstance(checks, dict):
        raise ValueError("Expected a settings_checks object for saved Pause")
    for store in ("pause", "application"):
        if store in checks and checks[store] is not True:
            raise ValueError(f"Expected settings_checks.{store} to confirm saved Pause")
    if require_healthy:
        # These stores also contribute to the firmware's aggregate settings_ok.
        if "equipment_settings_ok" in status and status["equipment_settings_ok"] is not True:
            raise ValueError("Expected equipment_settings_ok to confirm healthy settings")
        for store in ("equipment", "clock", "fan", "wifi", "sensor_profiles"):
            if store in checks and checks[store] is not True:
                raise ValueError(f"Expected settings_checks.{store} to confirm healthy settings")
        details = status.get("equipment_storage_checks", {})
        if not isinstance(details, dict):
            raise ValueError("Expected an equipment_storage_checks object")
        # Daily reservations gate only pumps with a configured limit.
        for key in ("storage", "configuration", "manual_events", "scheduled_runs"):
            if key in details and details[key] is not True:
                raise ValueError(f"Expected equipment_storage_checks.{key} to confirm healthy settings")
    flags = {}
    for field in ("schedule_resume_pending", "schedule_run_enabled", "pause_save_failed"):
        if field in status:
            if status[field] is not False:
                raise ValueError(f"Expected {field} to be false for a saved Pause")
            flags[field] = False
    return flags


def receipt_chip_revision(receipt, *, required=False):
    """A previous check must agree with an actual observation in this receipt."""
    revision = None
    if "chip_revision" in receipt:
        revision = validate_chip_revision(receipt["chip_revision"])
    elif required:
        raise ValueError("Receipt lacks an observed chip revision")
    if "checked_chip_revision" in receipt and validate_chip_revision(receipt["checked_chip_revision"]) != revision:
        raise ValueError("Receipt chip revision check differs from its observation")
    return revision


def chip_revision_range(data):
    legacy, minimum, maximum = struct.unpack_from("<BHH", data, 14)
    # Match the pinned esptool write_flash preflight for legacy S3 headers.
    if maximum == 0 or (maximum == 65535 and minimum == 0 and legacy):
        return legacy * 100, 65535
    if minimum > maximum:
        raise ValueError("Inverted ESP32-S3 image chip revision range")
    # An open upper bound (65535) cannot be the only eligible revision.
    return validate_chip_revision(minimum), maximum


def check_image_revision(bounds, revision):
    validate_chip_revision(revision)
    minimum, maximum = bounds
    if not minimum <= revision <= maximum:
        raise ValueError(f"ESP32-S3 chip revision {revision} outside image range {minimum}..{maximum}")


def verify_image_header(data, filename):
    # Espressif images have an eight-byte common header and a 16-byte extended header.
    if len(data) < IMAGE_HEADER_SIZE or data[0] != 0xe9:
        raise ValueError(f"Invalid ESP32 image header in {filename}")
    chip_id = int.from_bytes(data[12:14], "little")
    if chip_id != ESP32S3_IMAGE_CHIP_ID:
        raise ValueError(f"Incompatible {filename} chip ID {chip_id}; expected ESP32-S3")


def read_ota_image(path):
    if not S_ISREG(path.stat().st_mode):
        raise ValueError(f"Expected a regular OTA image file for {path.name}")
    with path.open("rb") as image_file:
        return image_file.read(FOUNDER_OTA_SLOT_BYTES + 1)


def verify_ota_image(path, *, chip_revision=None):
    return verify_ota_image_data(read_ota_image(path), path.name, chip_revision=chip_revision)


def verify_image_segments(data, footer_limit, label):
    if not 1 <= data[1] <= 16:
        raise ValueError(f"Invalid {label} segment count")
    cursor = IMAGE_HEADER_SIZE
    checksum = 0xef
    entry = int.from_bytes(data[4:8], "little")
    loaded = []
    destinations = []
    mapped_pages = set()
    for index in range(data[1]):
        start = cursor + SEGMENT_HEADER.size
        if start >= footer_limit:
            raise ValueError(f"Truncated {label} segment header")
        address, size = SEGMENT_HEADER.unpack_from(data, cursor)
        cursor = start + size
        if cursor >= footer_limit:
            raise ValueError(f"{label} segment extends beyond the image data")
        # Match save_segment in the pinned esptool for every image segment.
        if size % 4:
            raise ValueError(f"Invalid {label} segment length at index {index}: expected a multiple of four")
        segment = memoryview(data)[start:cursor]
        if not address:
            # esptool may insert multiple zero-address alignment segments.
            if any(segment):
                raise ValueError(f"Nonzero {label} padding segment at index {index}")
        elif size:
            end = address + size
            ranges = [(address, end)]
            shared_start = max(address, S3_DIRAM_IRAM_LOW)
            if shared_start < end <= S3_IRAM[1]:
                offset = S3_DIRAM_IRAM_LOW - S3_DRAM[0]
                ranges.append((shared_start - offset, end - offset))
            if any(a < right and left < b for a, b in ranges for left, right in destinations):
                raise ValueError(f"{label} load ranges overlap at index {index}")
            # Founder bootloader and OTA slot bases are page aligned. A
            # flash mapping preserves the payload offset within its page.
            for low, high in S3_FLASH_RANGES:
                if address >= high or end <= low:
                    continue
                if not low <= address < end <= high or address % S3_PAGE_BYTES != start % S3_PAGE_BYTES:
                    raise ValueError(f"Invalid {label} flash mapping at index {index}")
                # esptool rejects separate sections in one virtual flash page.
                # Include the final page of a segment spanning a page boundary.
                pages = range(address // S3_PAGE_BYTES, (end - 1) // S3_PAGE_BYTES + 1)
                if not mapped_pages.isdisjoint(pages):
                    raise ValueError(f"Duplicate {label} flash page at index {index}")
                mapped_pages.update(pages)
            if not any(low <= address < end <= high for low, high in S3_LOAD_RANGES):
                raise ValueError(f"Invalid {label} load range at index {index}")
            destinations.extend(ranges)
            loaded.append((address, end))
        if index == 0:
            first_segment = segment
        for byte in segment:
            checksum ^= byte

    checksum_offset = cursor | 15
    if checksum_offset + 1 != footer_limit:
        raise ValueError(f"Unexpected {label} image footer length")
    # The pinned esptool writer seeks over these bytes in a fresh file.
    # They are covered by the digest but not by the segment XOR.
    if any(data[cursor:checksum_offset]):
        raise ValueError(f"Nonzero {label} checksum padding")
    if data[checksum_offset] != checksum:
        raise ValueError(f"Invalid {label} image checksum")
    if not any(low <= start <= entry < end <= high for start, end in loaded for low, high in S3_CODE_RANGES):
        raise ValueError(f"Invalid {label} entry point outside loaded ESP32-S3 code")
    return first_segment


def verify_ota_image_data(data, filename, *, chip_revision=None):
    if len(data) > FOUNDER_OTA_SLOT_BYTES:
        raise ValueError("Application exceeds the Founder S3 OTA slot capacity")
    verify_image_header(data, filename)
    if data[23] != 1:
        raise ValueError("Invalid OTA segment count or missing image digest")
    footer_limit = len(data) - SHA256_SIZE
    first = verify_image_segments(data, footer_limit, "OTA")
    # The pinned Arduino/ESP-IDF layout stores the app descriptor in the first segment.
    if len(first) < APP_DESCRIPTOR_SIZE or first[:4] != APP_DESCRIPTOR_MAGIC:
        raise ValueError("Invalid OTA application descriptor")
    elf_end = APP_DESCRIPTOR_ELF_OFFSET + SHA256_SIZE
    elf_digest = bytes(first[APP_DESCRIPTOR_ELF_OFFSET:elf_end])
    if not any(elf_digest):
        raise ValueError("OTA application ELF fingerprint unavailable")
    if hashlib.sha256(data[:footer_limit]).digest() != data[footer_limit:]:
        raise ValueError("Invalid OTA image SHA-256")

    report = {
        "application_bytes": len(data),
        "application_sha256": hashlib.sha256(data).hexdigest(),
        "firmware_elf_sha256": elf_digest.hex(),
    }
    bounds = chip_revision_range(data)
    if chip_revision is not None:
        check_image_revision(bounds, chip_revision)
        report["checked_chip_revision"] = chip_revision
    # Independent of the version tag, including older images without a tag.
    if DEVICE_KEY_PEM.search(data):
        raise ValueError("Image contains a private device key and is restricted to local USB provisioning")
    embedded = bytes(first)
    marker = embedded.find(FOUNDER_VERSION_PREFIX, APP_DESCRIPTOR_SIZE)
    if marker != -1:
        start = marker + len(FOUNDER_VERSION_PREFIX)
        match = FOUNDER_VERSION.match(embedded, start, start + 32)
        if not match or embedded.find(FOUNDER_VERSION_PREFIX, start) != -1:
            raise ValueError("Invalid or duplicate Founder firmware version in OTA image")
        report["firmware_version"] = match.group()[:-1].decode("ascii")
        # The paired USB lab build contains an individual Core's TLS key.
        # Reject it even if renamed or copied into a normal build directory.
        if report["firmware_version"].startswith("access-lab."):
            raise ValueError("Private access-lab image is restricted to local USB provisioning")
        if embedded.startswith(PLAN_LEDGER_TAG, match.end()):
            report["supports_plan_ledger_v3"] = True
            offset = match.end() + len(PLAN_LEDGER_TAG)
            if embedded.startswith(PUBLISHER_TAG, offset):
                start = offset + len(PUBLISHER_TAG)
                pin = embedded[start:start + 65]
                if not re.fullmatch(rb"[0-9a-f]{64}\x00", pin) or pin[:-1] == b"0" * 64:
                    raise ValueError("Invalid embedded OTA publisher")
                report["ota_publisher_ed25519"] = pin[:-1].decode("ascii")
    return report


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("application", type=Path, help="Standalone Founder firmware.bin")
    parser.add_argument("--require-embedded-version", action="store_true",
                        help="Require the firmware version record present in recent Founder builds")
    parser.add_argument("--chip-revision", type=int, help="Check an observed ESP32-S3 revision (major * 100 + minor)")
    args = parser.parse_args()
    try:
        report = verify_ota_image(args.application, chip_revision=args.chip_revision)
        if args.require_embedded_version and "firmware_version" not in report:
            raise ValueError("Founder firmware version is missing from the OTA image")
    except (OSError, ValueError) as error:
        parser.error(str(error))
    print(json.dumps(report, indent=2))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
