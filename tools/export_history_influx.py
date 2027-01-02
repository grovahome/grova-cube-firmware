"""Convert selected series from a Founder live snapshot to local InfluxDB line protocol."""

import argparse
import json
import math
import os
from pathlib import Path
from tempfile import NamedTemporaryFile

from compare_actuation_history import check_capture_identity, read_history, selected_dated_series


def tag(text):
    if not isinstance(text, str) or not text or len(text.encode()) > 128 or not text.isprintable():
        raise ValueError("Invalid line protocol tag")
    return text.replace("\\", "\\\\").replace(",", "\\,").replace("=", "\\=").replace(" ", "\\ ")


def series_prefix(controller, source, signal, unit):
    return f"grova_history,controller={tag(controller)},signal={tag(signal)},source={tag(source)},unit={tag(unit)}"


def point_line(prefix, value, tick, epoch, age, capture=None):
    if (type(value) not in (int, float) or not math.isfinite(value) or type(tick) is not int or
            type(epoch) is not int or (age is not None and type(age) is not int)):
        raise ValueError("Invalid numeric field in history point")
    fields = f"value={value},uptime_ms={tick}i"
    if age is not None:
        fields += f",sample_age_ms={age}i,sampled_at_ms={(tick - age) & 0xffffffff}i"
    if capture is not None:
        check_capture_identity({"capture": capture})
        fields += f',cube_id="{capture["cube_id"]}",boot_session_id="{capture["boot_session_id"]}"'
    return f"{prefix} {fields} {epoch * 1_000_000_000}\n"


def export_history(source, destination, controller, selection, *, cube_id=None, boot=None, include_identity=False):
    if destination.resolve() == source.resolve():
        raise ValueError("Export needs a separate output file")
    history = read_history(source)
    capture = check_capture_identity(history, cube_id, boot)
    if include_identity and capture is None:
        raise ValueError("Including controller and boot identity requires an identified snapshot")
    ticks, epochs, selected = selected_dated_series(history, selection)
    counters = {"series": len(selected), "written_points": 0, "undated_samples": epochs.count(None),
                "missing_values_at_dated_samples": 0}
    temporary = None
    try:
        with NamedTemporaryFile("w", encoding="utf-8", newline="\n", dir=destination.parent,
                                prefix=".grova-history-", delete=False) as stream:
            temporary = Path(stream.name)
            for series in selected:
                prefix = series_prefix(controller, series["source"], series["signal"], series["unit"])
                ages = series.get("sample_age_ms", [None] * len(ticks))
                for tick, epoch, value, age in zip(ticks, epochs, series["values"], ages):
                    if epoch is None:
                        continue
                    if value is None:
                        counters["missing_values_at_dated_samples"] += 1
                        continue
                    stream.write(point_line(prefix, value, tick, epoch, age, capture if include_identity else None))
                    counters["written_points"] += 1
        if not counters["written_points"]:
            raise ValueError("No timestamped numeric points in selected series")
        os.replace(temporary, destination)
    finally:
        if temporary is not None:
            temporary.unlink(missing_ok=True)
    return counters


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("snapshot", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--controller", required=True, help="Controller tag for this snapshot")
    parser.add_argument("--expect-cube-id", help="Require this embedded controller identity")
    parser.add_argument("--expect-boot", help="Require this embedded boot session")
    parser.add_argument("--include-identity", action="store_true", help="Write verified controller and boot IDs as point fields")
    parser.add_argument("--series", nargs=2, metavar=("SOURCE", "SIGNAL"), action="append", required=True)
    args = parser.parse_args()
    try:
        print(json.dumps(export_history(args.snapshot, args.output, args.controller, args.series,
                                        cube_id=args.expect_cube_id, boot=args.expect_boot,
                                        include_identity=args.include_identity)))
    except (OSError, ValueError) as error:
        parser.exit(1, f"{error}\n")


if __name__ == "__main__":
    main()

