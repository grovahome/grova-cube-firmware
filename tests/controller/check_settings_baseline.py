"""Build only the pinned Founder reference and check an existing candidate harness."""

import argparse
import os
from pathlib import Path
import runpy
import subprocess
import sys
from tempfile import TemporaryDirectory
from zipfile import ZipFile

ROOT = Path(__file__).resolve().parents[2]
BASELINE = "74e2c9d9a39111beda0745d1c0eedb4fccd0c80d"  # Founder .572
ARDUINO_JSON = ROOT / ".pio/libdeps/grova_founder_s3/ArduinoJson/src"


def build_reference(directory):
    # Use the reviewed commit's own source list and generators. Never switch
    # the working tree, fetch a moving ref or substitute the candidate's code.
    archive = directory / "reference.zip"
    source = directory / "source"
    result = subprocess.run(
        ["git", "--no-replace-objects", "archive", "--format=zip", "--output", archive,
         BASELINE, "--", "include", "profiles", "src", "tests", "tools"],
        cwd=ROOT, env=dict(os.environ, GIT_NO_LAZY_FETCH="1"),
    )
    if result.returncode:
        raise SystemExit(
            f"Cannot export Founder .572 ({BASELINE}). Provide the trusted Git history "
            "or a verified bundle containing that commit. No fallback reference was used."
        )
    with ZipFile(archive) as files:
        files.extractall(source)
    if not (ARDUINO_JSON / "ArduinoJson.h").is_file():
        raise SystemExit("Build grova_founder_s3 first to install the ArduinoJson headers.")
    harness = runpy.run_path(str(source / "tests/controller/app_harness.py"))
    previous = directory / "founder-572.exe"
    command = harness["app_command"](source, directory, previous)
    subprocess.run([*command, "-I", ARDUINO_JSON], cwd=source, check=True)
    return previous


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("current", type=Path, help="Trusted executable from run_tests.py --save-app-harness")
    args = parser.parse_args()
    if not args.current.is_file():
        parser.error(f"Missing candidate harness: {args.current}")
    current = args.current.resolve()
    checker = Path(__file__).with_name("check_settings_upgrade.py")
    with TemporaryDirectory(prefix="grova-settings-baseline-") as temp:
        print(f"Building Founder .572 from {BASELINE}", flush=True)
        previous = build_reference(Path(temp).resolve())
        for options in ([], ["--failed-boot"]):
            subprocess.run([sys.executable, checker, previous, current, *options], cwd=ROOT, check=True)


if __name__ == "__main__":
    main()
