"""Build, package or verify the first-flash S3 image on the host."""
from pathlib import Path
import argparse, hashlib, json, shutil, subprocess, sys
from datetime import datetime, timezone

ROOT=Path(__file__).resolve().parents[1]
ENV='grova_founder_s3'
TARGET = {"environment": ENV, "chip": "esp32s3", "module": "ESP32-S3-WROOM-1-N16R8"}
COMPONENT_OFFSETS = {
    "bootloader.bin": 0,
    "partitions.bin": 0x8000,
    "boot_app0.bin": 0xe000,
    "firmware.bin": 0x10000,
}
FACTORY_NAME = "grova-core-s3-first-flash.bin"
ESP32S3_IMAGE_CHIP_ID = 9
FOUNDER_FLASH_BYTES = 16 * 1024 * 1024


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def verify_application_header(data):
    # Espressif images have an eight-byte common header and a 16-byte extended header.
    if len(data) < 24 or data[0] != 0xe9:
        raise ValueError("Invalid ESP32 image header in firmware.bin")
    chip_id = int.from_bytes(data[12:14], "little")
    if chip_id != ESP32S3_IMAGE_CHIP_ID:
        raise ValueError(f"Incompatible firmware.bin chip ID {chip_id}; expected ESP32-S3")


def verify_artifact(directory, entry, filename, offset):
    if not isinstance(entry, dict) or entry.get("file") != filename:
        raise ValueError(f"Expected manifest entry for {filename}")
    if entry.get("offset") != hex(offset):
        raise ValueError(f"Invalid offset for {filename}")
    with (directory / filename).open("rb") as artifact:
        data = artifact.read(FOUNDER_FLASH_BYTES + 1)
    if len(data) > FOUNDER_FLASH_BYTES:
        raise ValueError(f"{filename} exceeds the Founder S3 flash capacity")
    if entry.get("sha256") != hashlib.sha256(data).hexdigest():
        raise ValueError(f"SHA-256 mismatch for {filename}")
    if filename == "firmware.bin":
        verify_application_header(data)
    return data


def verify_package(directory):
    manifest = json.loads((directory / "manifest.json").read_text(encoding="utf-8"))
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
    offset = COMPONENT_OFFSETS["firmware.bin"]
    if merged[offset:offset + len(application)] != application:
        raise ValueError("Merged application differs from firmware.bin at its declared offset")


p=argparse.ArgumentParser(description=__doc__)
p.add_argument('--skip-build',action='store_true',help='Only package an already verified local build')
p.add_argument('--platformio-home',type=Path,default=Path.home()/'.platformio')
p.add_argument("--output-dir", type=Path, help="Destination for a new package (default: dist/core-s3)")
p.add_argument("--verify", type=Path, metavar="DIRECTORY", help="Verify an existing first-flash package")
a=p.parse_args()
if a.verify:
    if a.skip_build or a.output_dir:
        p.error("--verify cannot be combined with --skip-build or --output-dir")
    try:
        verify_package(a.verify)
    except (OSError, ValueError) as error:
        p.error(str(error))
    print(f"Verified Founder S3 package: {a.verify}")
    sys.exit(0)
if not a.skip_build:
    subprocess.run([sys.executable,'-m','platformio','run','-e',ENV],cwd=ROOT,check=True)
build=ROOT/'.pio/build'/ENV
packages=a.platformio_home/'packages'
parts = []
for name, offset in COMPONENT_OFFSETS.items():
    source = (packages / "framework-arduinoespressif32/tools/partitions" / name
              if name == "boot_app0.bin" else build / name)
    parts.append((name, offset, source))
for name,offset,path in parts:
    if not path.is_file(): raise SystemExit(f'Missing build component: {path}')
out = (a.output_dir or ROOT / "dist/core-s3").resolve()
out.mkdir(parents=True, exist_ok=True)
for name,offset,path in parts:shutil.copyfile(path,out/name)
factory = out / FACTORY_NAME
# Match PlatformIO: ROM bootloader header uses DIO even with QIO application flash.
command=[sys.executable,str(packages/'tool-esptoolpy/esptool.py'),'--chip','esp32s3','merge_bin',
         '--flash_mode','dio','--flash_freq','80m','--flash_size','16MB','-o',str(factory)]
for name,offset,path in parts:command.extend([hex(offset),str(out/name)])
subprocess.run(command,cwd=ROOT,check=True)
manifest={**TARGET,
          'generated_utc':datetime.now(timezone.utc).isoformat(),
          'source_commit':subprocess.check_output(['git','rev-parse','HEAD'],cwd=ROOT,text=True).strip(),
          'source_dirty':bool(subprocess.check_output(['git','status','--porcelain','--untracked-files=normal'],cwd=ROOT,text=True).strip()),
          'physical_acceptance':'OPEN','factory_image':{'file':factory.name,'offset':'0x0','sha256':sha(factory)},
          'components':[{'file':name,'offset':hex(offset),'sha256':sha(out/name)} for name,offset,path in parts]}
(out/'manifest.json').write_text(json.dumps(manifest,indent=2)+'\n',encoding='utf-8')
(out/'README.txt').write_text("""GROVA Founder S3 - first flash only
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
""",encoding='utf-8')
print(f'Packaged {factory} ({factory.stat().st_size} bytes)')
print(f'SHA-256: {manifest["factory_image"]["sha256"]}')
