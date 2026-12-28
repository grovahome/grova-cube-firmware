"""Exchange test-only NVS snapshots between two trusted native Founder harnesses."""

import argparse
from pathlib import Path
import struct
import subprocess
from tempfile import TemporaryDirectory


def run(binary, *args):
    subprocess.run([binary, *args], check=True, timeout=30)


def check_snapshot(path):
    if not path.is_file() or not path.stat().st_size:
        raise RuntimeError(f"Missing test snapshot {path.name}")


def failed_boot(previous, candidate, directory):
    """The old application owns both ends. Only the candidate sees pending verification."""
    for fixture, mode, argument in (
        ("plan-paused", "--plan-active-cut-load", "1"),
        ("budget-history", "--budget-history-load", "intact"),
        ("auto-reuse", "--storage-recovered", "0"),
    ):
        before, after = directory / fixture, directory / (fixture + "-rejected")
        run(previous, f"--{fixture}-save", before)
        check_snapshot(before)
        expected = before.read_bytes()
        if fixture == "auto-reuse":
            # This schema 3 fixture starts released. In the native harness's
            # length-prefixed map only the saved Rest byte may change.
            key = b"vgrow-rest/enabled"
            gate = struct.pack("=I", len(key)) + key + struct.pack("=I", 1)
            if expected.count(gate + b"\x00") != 1:
                raise RuntimeError("Expected a saved release in the original snapshot")
            expected = expected.replace(gate + b"\x00", gate + b"\x01")
        run(candidate, "--ota-boot-still-pending", before, after)
        check_snapshot(after)
        if after.read_bytes() != expected:
            raise RuntimeError(f"Unexpected stored changes after failed boot for {fixture}")
        run(previous, mode, after, argument)
        print(f"Failed boot and return to previous reader passed for {fixture}", flush=True)


def sensor_exchange(writer, reader, directory):
    """Only the unchanged named source may resume the automatic fan."""
    snapshot = directory / "bound-sensor"
    run(writer, "--bound-sensor-save", snapshot)
    check_snapshot(snapshot)
    for mode in ("load", "changed", "legacy"):
        run(reader, f"--bound-sensor-{mode}", snapshot)
        print(f"bound sensor {mode} passed", flush=True)

    # A restore can fail before the target write or after it reached storage.
    # Both versions must keep outputs paused on restart until explicit release.
    for scope in ("equipment", "virtual"):
        for fault in ("operation", "readback"):
            restored = directory / f"{scope}-{fault}-restore"
            run(writer, "--bound-sensor-restore", snapshot, scope, fault, restored)
            check_snapshot(restored)
            run(reader, "--bound-sensor-restored", restored, scope, fault)
            print(f"{scope} restore with {fault} failure passed", flush=True)


def exchange(writer, reader, directory):
    for mode in ("plan", "plan-paused", "plan-reserved", "plan-history", "auto", "fan", "backup"):
        snapshot = directory / mode
        run(writer, f"--{mode}-save", snapshot)
        check_snapshot(snapshot)
        run(reader, f"--{mode}-load", snapshot)
        print(f"{mode} passed", flush=True)

    sensor_exchange(writer, reader, directory)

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
    parser.add_argument("--failed-boot", action="store_true",
                        help="Test the return to the previous reader after the candidate fails confirmation")
    args = parser.parse_args()
    previous, current = args.previous.resolve(strict=True), args.current.resolve(strict=True)
    if previous.samefile(current):
        parser.error("Provide two different native builds")
    if args.failed_boot:
        with TemporaryDirectory(prefix="grova-failed-boot-") as directory:
            failed_boot(previous, current, Path(directory))
        return
    for direction, writer, reader in (("upgrade", previous, current), ("downgrade", current, previous)):
        print(f"Testing {direction} from {writer} to {reader}", flush=True)
        with TemporaryDirectory(prefix="grova-settings-") as directory:
            exchange(writer, reader, Path(directory))


if __name__ == "__main__":
    main()
