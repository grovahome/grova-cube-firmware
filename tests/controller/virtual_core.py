"""Build and run an isolated Founder fixture, with one JSON request per line."""

import argparse
from pathlib import Path
import subprocess
import sys

from app_harness import app_command

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tests"))
from host_build import build_directory


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--compiler", default="g++")
    parser.add_argument("--zig", action="store_true")
    args = parser.parse_args()
    if not (ROOT / ".pio/libdeps/grova_founder_s3/ArduinoJson/src/ArduinoJson.h").is_file():
        parser.error("Missing ArduinoJson for grova_founder_s3. See docs/virtual-core.md.")
    with build_directory("grova-virtual-core-") as directory:
        binary = directory / "virtual-core.exe"
        command = app_command(ROOT, directory, binary, args.compiler, args.zig)
        subprocess.run(command, cwd=ROOT, stdin=subprocess.DEVNULL, stdout=sys.stderr, check=True)
        if sys.stdin.isatty():
            print('Ready. Enter {"status":true} or see docs/virtual-core.md.', file=sys.stderr)
        return subprocess.run([binary, "--virtual-core"], cwd=ROOT).returncode


if __name__ == "__main__":
    sys.exit(main())
