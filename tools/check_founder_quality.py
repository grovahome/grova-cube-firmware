"""Report standard S3 resource usage and exercise the native HTTP load fixture."""

import argparse
import gzip
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys

from embed_dashboard import read_dashboard

ROOT = Path(__file__).resolve().parents[1]
# Same section sets as the pinned PlatformIO espressif32 size check.
RAM = (".dram0.data", ".dram0.bss", ".noinit")
FLASH = (".iram0.text", ".iram0.vectors", ".dram0.data", ".flash.text", ".flash.rodata")
# Review budgets for software growth, separate from hardware capacity.
# Label, reference .591, ceiling. Host wall time varies by runner, report only.
BUDGETS = {
    "flash_bytes": ("Flash sections (B)", 2902273, 2 * 1024**2),
    "static_ram_bytes": ("Static RAM (B)", 137172, 144 * 1024),
    "app_bytes": ("Application file (B)", 2902640, 2 * 1024**2),
    "html_bytes": ("Dashboard HTML (B)", 1081700, 1200 * 1024),
    "gzip_bytes": ("Dashboard gzip (B)", 317423, 360 * 1024),
    "status_simulated_max_ms": ("Status, simulated maximum (ms)", None, 15),
    "status_host_p95_us": ("Status, host p95 (µs)", None, None),
    "retained_external_blocks": ("Extra PSRAM blocks after a cycle", None, 0),
}


def size_tool():
    name = "xtensa-esp32s3-elf-size" + (".exe" if os.name == "nt" else "")
    home = Path(os.environ.get("PLATFORMIO_CORE_DIR", Path.home() / ".platformio"))
    path = home / "packages/toolchain-xtensa-esp32s3/bin" / name
    return str(path) if path.is_file() else shutil.which(name) or name


def sections(output):
    sizes = {}
    for line in output.splitlines():
        parts = line.split()
        if parts and parts[0] in RAM + FLASH:
            if parts[0] in sizes or len(parts) < 2 or not parts[1].isdigit():
                raise ValueError(f"Invalid ELF section {parts[0]}")
            sizes[parts[0]] = int(parts[1])
    missing = set(RAM + FLASH) - sizes.keys()
    if missing:
        raise ValueError(f"Missing ELF sections {sorted(missing)}")
    return dict(static_ram_bytes=sum(sizes[key] for key in RAM), flash_bytes=sum(sizes[key] for key in FLASH))


def dashboard(application, packed, page):
    if not page or gzip.decompress(packed) != page:
        raise ValueError("HTTP gzip differs from dashboard sources")
    if application.count(packed) != 1 or page in application:
        raise ValueError("Expected one gzip member and no plain copy in the application")
    return dict(app_bytes=len(application), gzip_bytes=len(packed), html_bytes=len(page))


def report(values):
    if values.get("dashboard_downloads") != 32 or values.get("status_requests") != 128:
        raise ValueError("Incomplete simulated load run")
    rows = ["## Founder S3 quality checks", "",
            "| Measurement | Current | Change from .591 | Limit | Result |",
            "| --- | ---: | ---: | ---: | --- |"]
    failures = []
    for key, (label, baseline, limit) in BUDGETS.items():
        value = values.get(key)
        if type(value) is not int or value < 0:
            raise ValueError(f"Invalid measurement for {key}")
        delta = "—" if baseline is None else f"{value - baseline:+,}"
        bound = "—" if limit is None else f"{limit:,}"
        result = "Reported" if limit is None else "Pass"
        if limit is not None and value > limit:
            failures.append(key)
            result = "Over limit"
        rows.append(f"| {label} | {value:,} | {delta} | {bound} | {result} |")
    rows += ["", "32 HTML downloads in pairs with 128 status requests and simulated backpressure.",
             "The model advances by 5 ms per turn. Host p95 includes one web service pass.",
             "These timings do not measure an ESP32 or a wireless network."]
    return "\n".join(rows) + "\n", failures


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--build", type=Path, default=ROOT / ".pio/build/grova_founder_s3")
    parser.add_argument("--dashboard-gzip", type=Path, required=True)
    parser.add_argument("--harness", type=Path, required=True)
    parser.add_argument("--json", type=Path)
    args = parser.parse_args()
    size = subprocess.check_output([size_tool(), "-A", args.build / "firmware.elf"], text=True)
    metrics = sections(size)
    metrics.update(dashboard((args.build / "firmware.bin").read_bytes(),
                             args.dashboard_gzip.read_bytes(), read_dashboard().encode()))
    fixture = subprocess.check_output([args.harness.resolve(), "--quality-load"], text=True, cwd=ROOT, timeout=60)
    load = json.loads(fixture)
    if not isinstance(load, dict) or load.keys() & metrics.keys():
        raise ValueError("Invalid HTTP load results")
    metrics.update(load)
    summary, failures = report(metrics)
    print(summary)
    if args.json:
        args.json.write_text(json.dumps(metrics, indent=2) + "\n", encoding="utf-8")
    if os.environ.get("GITHUB_STEP_SUMMARY"):
        with open(os.environ["GITHUB_STEP_SUMMARY"], "a", encoding="utf-8") as output:
            output.write(summary)
    if failures:
        sys.exit("Review resource regression in " + ", ".join(failures))


if __name__ == "__main__":
    main()
