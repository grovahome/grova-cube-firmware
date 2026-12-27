"""Build, package or verify the first-flash S3 image on the host."""
from pathlib import Path
import argparse, hashlib, json, math, os, shutil, struct, subprocess, sys
from datetime import datetime, timezone
from stat import S_ISREG
from tempfile import TemporaryDirectory, mkdtemp

from firmware_image import (check_image_revision, chip_revision_range, parse_application_digest, read_ota_image,
                            verify_image_header, verify_image_segments, verify_ota_image_data)
from manifest_signature import FIRST_FLASH_SIGNATURE_NAMESPACE, verify_manifest_signature

ROOT=Path(__file__).resolve().parents[1]
SENSOR_NOTICE = ROOT / "docs" / "third-party" / "VL53L0X.txt"
ENV='grova_founder_s3'
SIGNED_ENV='grova_founder_s3_signed'
TARGET = {"environment": ENV, "chip": "esp32s3", "module": "ESP32-S3-WROOM-1-N16R8"}
COMPONENT_OFFSETS = {
    "bootloader.bin": 0,
    "partitions.bin": 0x8000,
    "boot_app0.bin": 0xe000,
    "firmware.bin": 0x10000,
}
FACTORY_NAME = "grova-core-s3-first-flash.bin"
FOUNDER_BOOTLOADER_FLASH_PARAMS = b"\x02\x4f"  # DIO, 16 MiB, 80 MHz
FOUNDER_FLASH_BYTES = 16 * 1024 * 1024
OTA_DATA_BYTES = 0x2000
# Unmodified tools/partitions/boot_app0.bin from the pinned espressif32@6.13.0 framework.
FOUNDER_INITIAL_OTA_DATA_SHA256 = "f94c5d786a7a8fab06ac5d10e33bf37711a6697636dc037559ea19cc410a17f0"
PARTITION_TABLE_SECTOR_END = COMPONENT_OFFSETS["partitions.bin"] + 0x1000
PARTITION_ENTRY = struct.Struct("<HBBII16sI")
PARTITION_CHECKSUM_MARKER = b"\xeb\xeb" + b"\xff" * 14
MAX_MANIFEST_BYTES = 16 * 1024


def sha(path):
    digest = hashlib.sha256()
    with path.open("rb") as stream:
        for block in iter(lambda: stream.read(128 * 1024), b""):
            digest.update(block)
    return digest.hexdigest()


def package_file(directory, filename):
    path = directory / filename
    if not S_ISREG(path.lstat().st_mode):
        raise ValueError(f"Expected a regular package file for {filename}")
    return path


def verify_artifact(directory, entry, filename, offset):
    if not isinstance(entry, dict) or entry.get("file") != filename:
        raise ValueError(f"Expected manifest entry for {filename}")
    if entry.get("offset") != hex(offset):
        raise ValueError(f"Invalid offset for {filename}")
    with package_file(directory, filename).open("rb") as artifact:
        data = artifact.read(FOUNDER_FLASH_BYTES + 1)
    if len(data) > FOUNDER_FLASH_BYTES:
        raise ValueError(f"{filename} exceeds the Founder S3 flash capacity")
    if entry.get("sha256") != hashlib.sha256(data).hexdigest():
        raise ValueError(f"SHA-256 mismatch for {filename}")
    return data


def application_identity(data):
    image = verify_ota_image_data(data, "firmware.bin")
    return {key: image[key] for key in ("firmware_elf_sha256", "firmware_version") if key in image}


def verify_partition_layout(table, application_offset, application_size, ota_data_offset):
    # The ESP-IDF table reserves 0xc00 bytes for 32-byte records and padding.
    if not table or len(table) > 0xc00 or len(table) % PARTITION_ENTRY.size:
        raise ValueError("Invalid partition table size")
    ota0 = None
    ota1 = []
    ota_data_ranges = []
    nvs_partitions = []
    history_partitions = []
    other_ranges = []
    checksum_seen = False
    for index in range(0, len(table), PARTITION_ENTRY.size):
        record = table[index:index + PARTITION_ENTRY.size]
        if record == b"\xff" * PARTITION_ENTRY.size:
            if table[index:] != b"\xff" * (len(table) - index):
                raise ValueError("Partition table padding after the end marker is not erased")
            break
        if checksum_seen:
            raise ValueError("Invalid partition table entry after checksum")
        if record.startswith(PARTITION_CHECKSUM_MARKER):
            if record[16:] != hashlib.md5(table[:index], usedforsecurity=False).digest():
                raise ValueError("Invalid partition table checksum")
            checksum_seen = True
            continue
        magic, kind, subtype, offset, size, label, flags = PARTITION_ENTRY.unpack(record)
        if magic != 0x50aa:
            raise ValueError("Invalid partition table entry")
        # default_16MB.csv declares no encryption or other per-partition flags.
        if flags:
            raise ValueError(f"Unsupported Founder partition flags {flags:#x} at {offset:#x}")
        end = offset + size
        if size == 0 or end > FOUNDER_FLASH_BYTES:
            raise ValueError(
                f"Invalid partition range at {offset:#x} with size {size:#x} for 16 MiB flash")
        if offset < PARTITION_TABLE_SECTOR_END:
            raise ValueError(f"Partition at {offset:#x} overlaps the bootloader or partition table area")
        if label.partition(b"\x00")[0] == b"nvs":
            nvs_partitions.append((kind, subtype, offset, size))
        if label.partition(b"\x00")[0] == b"spiffs":
            history_partitions.append((kind, subtype, offset, size))
        if kind == 0x00 and subtype not in (0x10, 0x11):
            raise ValueError("Founder requires exactly the ota_0 and ota_1 application slots")
        if (kind, subtype) == (0x00, 0x10):
            if ota0 is not None:
                raise ValueError("Duplicate ota_0 partition")
            ota0 = (offset, size)
        else:
            other_ranges.append((offset, end))
            if (kind, subtype) == (0x01, 0x00):
                ota_data_ranges.append((offset, size))
            if (kind, subtype) == (0x00, 0x11):
                ota1.append((offset, size))
    else:
        raise ValueError("Missing partition table end marker")
    if not checksum_seen:
        raise ValueError("Missing partition table checksum")
    if ota0 is None or ota0[0] != application_offset:
        raise ValueError("Missing ota_0 application partition at the declared offset")
    if application_size > ota0[1]:
        raise ValueError("firmware.bin does not fit the ota_0 application partition")
    if ota0[1] % 0x1000:
        raise ValueError("ota_0 size must cover whole flash sectors")
    application_end = application_offset + ota0[1]
    if any(start < application_end and application_offset < end for start, end in other_ranges):
        raise ValueError("ota_0 overlaps another partition")
    if ota_data_ranges != [(ota_data_offset, OTA_DATA_BYTES)]:
        raise ValueError("Expected one two-sector OTA data partition at the boot_app0.bin offset")
    other_ranges.sort()
    for (_, previous_end), (start, _) in zip(other_ranges, other_ranges[1:]):
        if start < previous_end:
            raise ValueError("Partitions overlap outside ota_0")
    # Preferences uses the default nvs partition in the pinned default_16MB.csv.
    if nvs_partitions != [(0x01, 0x02, 0x9000, 0x5000)]:
        raise ValueError("Expected the Founder nvs settings partition at 0x9000 with size 0x5000")
    # Old packages may omit optional checkpoint storage. A named volume
    # must match the exact default_16MB.csv range accepted at runtime.
    if history_partitions and history_partitions != [(0x01, 0x82, 0xc90000, 0x360000)]:
        raise ValueError("Expected one Founder spiffs data partition at 0xc90000 with size 0x360000")
    if len(ota1) != 1:
        raise ValueError("Expected one secondary ota_1 application partition")
    ota1_offset, ota1_size = ota1[0]
    if ota1_offset < application_end or ota1_offset % 0x10000:
        raise ValueError("ota_1 must start on a 64 KiB boundary after ota_0")
    if ota1_size < application_size:
        raise ValueError("firmware.bin does not fit the ota_1 application partition")
    if ota1_size % 0x1000:
        raise ValueError("ota_1 size must cover whole flash sectors")
    # Preserve overlap diagnostics before the pinned generator's minimum alignment check.
    if any(start % 4 for start, _ in other_ranges):
        raise ValueError("Founder data partition offset must be a multiple of four bytes")


def verify_merged_bootloader(standalone, merged):
    verify_image_header(standalone, "bootloader.bin")
    # The unsigned PlatformIO bootloader has no padding after its optional digest.
    if standalone[23] == 1:
        digest_size = hashlib.sha256().digest_size
        image, digest = standalone[:-digest_size], standalone[-digest_size:]
        if len(image) < 24 or hashlib.sha256(image).digest() != digest:
            raise ValueError("Invalid bootloader.bin embedded SHA-256")
    elif standalone[23] == 0:
        image = standalone
    else:
        raise ValueError("Invalid bootloader.bin digest flag")
    verify_image_segments(image, len(image), "bootloader")

    # esptool merge_bin sets the ROM flash parameters and refreshes the digest.
    expected = image[:2] + FOUNDER_BOOTLOADER_FLASH_PARAMS + image[4:]
    if standalone[23] == 1:
        expected += hashlib.sha256(expected).digest()
    if merged[:len(expected)] != expected:
        raise ValueError("Merged bootloader differs from the expected Founder image")


def verify_erased_gaps(merged, components):
    previous_end = 0
    for filename, offset in sorted(COMPONENT_OFFSETS.items(), key=lambda entry: entry[1]):
        if offset < previous_end:
            raise ValueError(f"Merged component overlaps {filename}")
        if merged.count(b"\xff", previous_end, offset) != offset - previous_end:
            raise ValueError(f"Unexpected data before {filename} in the merged image")
        previous_end = offset + len(components[filename])
    if merged.count(b"\xff", previous_end) != len(merged) - previous_end:
        raise ValueError("Unexpected data after firmware.bin in the merged image")


def read_manifest_bytes(path):
    with path.open("rb") as source:
        raw = source.read(MAX_MANIFEST_BYTES + 1)
    if len(raw) > MAX_MANIFEST_BYTES:
        raise ValueError("Manifest exceeds 16 KiB")
    return raw


def parse_manifest(raw):
    def finite_number(text):
        value = float(text)
        if not math.isfinite(value):
            raise ValueError("Non-finite number in package manifest")
        return value

    def unique_fields(pairs):
        fields = {}
        for name, value in pairs:
            if name in fields:
                raise ValueError(f"Duplicate manifest field: {name}")
            fields[name] = value
        return fields

    try:
        return json.loads(raw.decode("utf-8"), object_pairs_hook=unique_fields,
                          parse_constant=finite_number, parse_float=finite_number)
    except RecursionError as error:
        raise ValueError("Manifest nesting exceeds the JSON parser limit") from error


def verify_package(directory, *, signature=None, publisher_key=None, expected_application_sha256=None, chip_revision=None):
    if expected_application_sha256 is not None:
        expected_application_sha256 = parse_application_digest(expected_application_sha256)
    raw = read_manifest_bytes(package_file(directory, "manifest.json"))
    signature_verified = verify_manifest_signature(raw, signature, publisher_key, FIRST_FLASH_SIGNATURE_NAMESPACE)
    manifest = parse_manifest(raw)
    if not isinstance(manifest, dict):
        raise ValueError("Manifest must be a JSON object")
    for key, expected in TARGET.items():
        if manifest.get(key) != expected:
            raise ValueError(f"Incompatible manifest {key}; expected {expected}")

    components = manifest.get("components")
    if not isinstance(components, list) or len(components) != len(COMPONENT_OFFSETS):
        raise ValueError("Manifest must list all Founder S3 components")
    verified_components = {}
    for entry in components:
        filename = entry.get("file") if isinstance(entry, dict) else None
        if (not isinstance(filename, str) or filename not in COMPONENT_OFFSETS or
                filename in verified_components):
            raise ValueError("Manifest components contain an unknown or duplicate file")
        verified_components[filename] = verify_artifact(
            directory, entry, filename, COMPONENT_OFFSETS[filename])
    merged = verify_artifact(directory, manifest.get("factory_image"), FACTORY_NAME, 0)
    application = verified_components["firmware.bin"]
    identity = application_identity(application)
    if "application_identity" in manifest and manifest["application_identity"] != identity:
        raise ValueError("Manifest application identity differs from firmware.bin")
    if expected_application_sha256 is not None and hashlib.sha256(application).hexdigest() != expected_application_sha256:
        raise ValueError("Packaged firmware.bin differs from the expected application SHA-256")
    offset = COMPONENT_OFFSETS["firmware.bin"]
    if merged[offset:offset + len(application)] != application:
        raise ValueError("Merged application differs from firmware.bin at its declared offset")
    table = verified_components["partitions.bin"]
    table_offset = COMPONENT_OFFSETS["partitions.bin"]
    if merged[table_offset:table_offset + len(table)] != table:
        raise ValueError("Merged partition table differs from partitions.bin")
    boot_app = verified_components["boot_app0.bin"]
    boot_app_offset = COMPONENT_OFFSETS["boot_app0.bin"]
    if len(boot_app) != OTA_DATA_BYTES:
        raise ValueError("boot_app0.bin must occupy exactly two OTA data sectors")
    if merged[boot_app_offset:boot_app_offset + len(boot_app)] != boot_app:
        raise ValueError("Merged boot_app0.bin differs from its standalone file")
    if hashlib.sha256(boot_app).hexdigest() != FOUNDER_INITIAL_OTA_DATA_SHA256:
        raise ValueError("Unexpected initial Founder OTA boot selection in boot_app0.bin")
    bootloader = verified_components["bootloader.bin"]
    verify_merged_bootloader(bootloader, merged)
    boot_min, boot_max = chip_revision_range(bootloader)
    app_min, app_max = chip_revision_range(application)
    common = max(boot_min, app_min), min(boot_max, app_max, 65534)
    if common[0] > common[1]:
        raise ValueError("Bootloader and application have no common ESP32-S3 chip revision")
    if chip_revision is not None:
        check_image_revision(common, chip_revision)
    verify_partition_layout(table, offset, len(application), boot_app_offset)
    verify_erased_gaps(merged, verified_components)
    return signature_verified


PACKAGE_README = """GROVA Founder S3 - first flash only
==================================
Target: ESP32-S3-WROOM-1-N16R8. OLED: SSD1317, 128 SEG x 64 COM.
Hardware acceptance remains OPEN. Resolve GPIO46/BOOT entry before flashing.

Preferred from the firmware repo (COM7 is an example; use the actual board port):
  pio run -e grova_founder_s3 -t upload --upload-port COM7
  pio device monitor --port COM7 --baud 115200

The merged image belongs at offset 0x0, ONLY for the first flash of a blank board.
It also overwrites the NVS range. Do not use it for routine updates of a configured
board; use the normal PlatformIO upload or application OTA instead.

At boot the board is in Rest. With no credentials it opens GROVA-<full MAC>.
OLED shows the setup key. If the screen is blank, enter setup plus newline in USB
serial. Credentials are printed only on that explicit USB request.
Serial commands: status | setup | display <rotation 0..3> <row offset 0..95>
Display default: rotation 0, offset 80 (provisional 64-MUX panel profile).

Verify this directory from the firmware repository with
  python tools/package_firmware.py --verify <package directory>
"""


def assemble_package(package, packages, *, signed_profile=False):
    source_commit = subprocess.check_output(["git", "rev-parse", "HEAD"], cwd=ROOT, text=True).strip()
    source_dirty = bool(subprocess.check_output(
        ["git", "status", "--porcelain", "--untracked-files=normal"], cwd=ROOT, text=True).strip())
    build_root = Path(os.environ.get("PLATFORMIO_BUILD_DIR") or ".pio/build").expanduser()
    build = ROOT / build_root / (SIGNED_ENV if signed_profile else ENV)
    sources = {name: build / name for name in COMPONENT_OFFSETS}
    sources["boot_app0.bin"] = packages / "framework-arduinoespressif32/tools/partitions/boot_app0.bin"
    for source in sources.values():
        if not source.is_file():
            raise ValueError(f"Missing build component: {source}")
    # Check before staging a possible private lab build. Write only the bytes
    # that passed the check, even if the source file changes during packaging.
    application = read_ota_image(sources.pop("firmware.bin"))
    identity = application_identity(application)
    elf = build / "firmware.elf"
    if signed_profile and not elf.is_file():
        raise ValueError("Signed release staging requires firmware.elf")
    if elf.exists() and (not elf.is_file() or sha(elf) != identity["firmware_elf_sha256"]):
        raise ValueError("Build firmware.elf differs from the ELF fingerprint embedded in firmware.bin")
    (package / "firmware.bin").write_bytes(application)
    for name, source in sources.items():
        shutil.copyfile(source, package / name)
    factory = package / FACTORY_NAME
    # The ROM bootloader header uses DIO even with QIO application flash.
    command = [sys.executable, str(packages / "tool-esptoolpy/esptool.py"), "--chip", "esp32s3", "merge_bin",
               "--flash_mode", "dio", "--flash_freq", "80m", "--flash_size", "16MB", "-o", str(factory)]
    for name, offset in COMPONENT_OFFSETS.items():
        command.extend([hex(offset), str(package / name)])
    subprocess.run(command, cwd=ROOT, check=True, stdout=subprocess.DEVNULL if signed_profile else None)
    manifest = {
        **TARGET,
        "generated_utc": datetime.now(timezone.utc).isoformat(),
        "source_commit": source_commit,
        "source_dirty": source_dirty,
        "physical_acceptance": "OPEN",
        "application_identity": identity,
        "factory_image": {"file": factory.name, "offset": "0x0", "sha256": sha(factory)},
        "components": [{"file": name, "offset": hex(offset), "sha256": sha(package / name)}
                       for name, offset in COMPONENT_OFFSETS.items()],
    }
    if signed_profile:
        # Both profiles target the same S3 hardware and OTA catalog.
        manifest["build_profile"] = SIGNED_ENV
    (package / "manifest.json").write_text(json.dumps(manifest, indent=2) + "\n", encoding="utf-8")
    verify_package(package)
    if not signed_profile:
        notice = SENSOR_NOTICE.read_text(encoding="utf-8")
        (package / "README.txt").write_text(PACKAGE_README + "\n" + notice, encoding="utf-8")
    return manifest["factory_image"]["sha256"]


def update_package(staged, destination):
    """Update only managed files, with rollback if any replacement fails."""
    names = (*COMPONENT_OFFSETS, FACTORY_NAME, "README.txt", "manifest.json")
    previous = Path(mkdtemp(prefix=".founder-previous-", dir=destination.parent))
    keep_previous = False
    originals = set()
    try:
        # Back up all regular targets before touching the destination. A symlink
        # or directory in any managed position is a conflict, even for README.
        for name in names:
            package_file(staged, name)
            target = destination / name
            try:
                mode = target.lstat().st_mode
            except FileNotFoundError:
                continue
            if not S_ISREG(mode):
                raise OSError(f"Cannot replace non-regular package file: {target}")
            shutil.copy2(target, previous / name)
            originals.add(name)

        try:
            for name in names:  # Publish the manifest last.
                (staged / name).replace(destination / name)
        except BaseException:
            # A missing staging file means the rename took effect, even if an
            # interruption arrived immediately afterwards.
            keep_previous = True
            failed = []
            for name in reversed(names):
                try:
                    if (staged / name).exists():
                        continue
                    if name in originals:
                        os.replace(previous / name, destination / name)
                    else:
                        (destination / name).unlink(missing_ok=True)
                except OSError:
                    failed.append(name)
            if failed:
                raise RuntimeError(f"Package rollback failed for {failed}. Previous files retained in {previous}")
            keep_previous = False
            raise
    finally:
        if not keep_previous:
            shutil.rmtree(previous)


def create_package(destination, packages):
    destination.parent.mkdir(parents=True, exist_ok=True)
    with TemporaryDirectory(prefix=".founder-package-", dir=destination.parent) as temporary:
        staged = Path(temporary) / "package"
        staged.mkdir()
        digest = assemble_package(staged, packages)
        if destination.exists():
            update_package(staged, destination)
        else:
            staged.rename(destination)
    return digest


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--skip-build", action="store_true", help="Package an existing local build")
    parser.add_argument("--platformio-home", type=Path, default=Path.home() / ".platformio")
    parser.add_argument("--output-dir", type=Path, help="Destination for the package (default: dist/core-s3)")
    parser.add_argument("--verify", type=Path, metavar="DIRECTORY", help="Verify an existing first-flash package")
    parser.add_argument("--expect-application-sha256", help="With --verify, require the independently selected firmware.bin digest")
    parser.add_argument("--chip-revision", type=int, help="With --verify, check both bootloader and application for the observed S3 revision")
    parser.add_argument("--signature", type=Path, help="Detached OpenSSH signature for the package manifest")
    parser.add_argument("--publisher-key", type=Path, help="Trusted OpenSSH Ed25519 publisher public key")
    args = parser.parse_args()
    if args.verify and (args.skip_build or args.output_dir):
        parser.error("--verify cannot be combined with --skip-build or --output-dir")
    if not args.verify and (args.signature is not None or args.publisher_key is not None):
        parser.error("Package signature options require --verify")
    if not args.verify and args.chip_revision is not None:
        parser.error("--chip-revision requires --verify")
    if not args.verify and args.expect_application_sha256 is not None:
        parser.error("--expect-application-sha256 requires --verify")
    try:
        if args.verify:
            signed = verify_package(args.verify, signature=args.signature, publisher_key=args.publisher_key,
                                    expected_application_sha256=args.expect_application_sha256, chip_revision=args.chip_revision)
            print(f"Verified Founder S3 package: {args.verify}")
            if args.chip_revision is not None:
                print(f"Verified bootloader and application for ESP32-S3 chip revision {args.chip_revision}")
            if signed:
                print("Verified package manifest signature against the trusted publisher key")
            return
        if not args.skip_build:
            subprocess.run([sys.executable, "-m", "platformio", "run", "-e", ENV], cwd=ROOT, check=True)
        destination = (args.output_dir or ROOT / "dist/core-s3").resolve()
        digest = create_package(destination, args.platformio_home.resolve() / "packages")
    except (OSError, ValueError, RuntimeError, subprocess.CalledProcessError) as error:
        parser.error(str(error))
    factory = destination / FACTORY_NAME
    print(f"Packaged {factory} ({factory.stat().st_size} bytes)")
    print(f"SHA-256: {digest}")


if __name__ == "__main__":
    main()
