"""Exchange test-only NVS snapshots between two trusted native Founder harnesses."""

import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory


def exchange(writer, reader, directory):
    def run(binary, *args):
        subprocess.run([binary, *args], check=True, timeout=30)

    def check_snapshot(path):
        if not path.is_file() or not path.stat().st_size:
            raise RuntimeError(f"Missing test snapshot {path.name}")

    for mode in ("plan", "plan-paused", "plan-reserved", "plan-history"):
        snapshot = directory / mode
        run(writer, f"--{mode}-save", snapshot)
        check_snapshot(snapshot)
        run(reader, f"--{mode}-load", snapshot)
        print(f"{mode} passed", flush=True)

    partial, wrapped = directory / "partial", directory / "wrapped"
    run(writer, "--event-journal-save", partial, wrapped)
    for path in (partial, wrapped):
        check_snapshot(path)
        run(reader, "--event-journal-load", path, path.name)
        print(f"manual journal {path.name} passed", flush=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("previous", type=Path, help="Older trusted founder_app_tests executable")
    parser.add_argument("current", type=Path, help="Newer trusted founder_app_tests executable")
    args = parser.parse_args()
    previous, current = args.previous.resolve(strict=True), args.current.resolve(strict=True)
    if previous.samefile(current):
        parser.error("Provide two different native builds")
    for direction, writer, reader in (("upgrade", previous, current), ("downgrade", current, previous)):
        print(f"Testing {direction} from {writer} to {reader}", flush=True)
        with TemporaryDirectory(prefix="grova-settings-") as directory:
            exchange(writer, reader, Path(directory))


if __name__ == "__main__":
    main()
