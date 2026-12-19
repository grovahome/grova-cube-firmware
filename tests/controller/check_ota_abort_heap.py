"""Check Founder OTA buffer lifetime against simulated flash."""

import argparse
import os
from pathlib import Path
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tests"))
sys.path.insert(0, str(ROOT / "tools"))
from host_build import build_directory
from founder_updater import founder_updater


def exercise(source, directory, args):
    # Instrument only Updater.cpp. Treat the stock array delete as a
    # release so the baseline isolates the lost header allocation.
    source = source.replace("malloc(", "heap::allocate(").replace("free(", "heap::release(")
    if args.stock:
        source = source.replace("delete[] _buffer;", "heap::release(_buffer);")
    (directory / "tested_updater.inc").write_text(source, encoding="utf-8")
    binary = directory / "ota_abort_heap.exe"
    compiler = [args.compiler] + (["c++"] if args.zig else [])
    if args.stock:
        compiler.append("-DGROVA_TEST_STOCK_UPDATER")
    subprocess.run([*compiler, "-std=c++17", "-I", directory, ROOT / "tests/controller/ota_abort_heap.cpp",
                    "-o", binary], check=True)
    return subprocess.run([binary]).returncode


if __name__ == "__main__":
    platformio = Path(os.environ.get("PLATFORMIO_CORE_DIR", Path.home() / ".platformio"))
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--compiler", default="g++")
    parser.add_argument("--zig", action="store_true")
    parser.add_argument("--stock", action="store_true",
                        help="Reproduce the original leak with the installed upstream source (expect exit 1)")
    parser.add_argument("--source", type=Path,
                        default=platformio / "packages/framework-arduinoespressif32/libraries/Update/src")
    args = parser.parse_args()
    with build_directory("grova-updater-") as directory:
        for name in ("Arduino.h", "esp_ota_ops.h", "esp_partition.h", "esp_spi_flash.h",
                     "esp_image_format.h", "MD5Builder.h"):
            (directory / name).touch()
        (directory / "Update.h").write_bytes((args.source / "Update.h").read_bytes())
        original = (args.source / "Updater.cpp").read_text(encoding="utf-8")
        sys.exit(exercise(original if args.stock else founder_updater(original), directory, args))
