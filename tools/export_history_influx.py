"""Convert selected series from a Founder live snapshot to local InfluxDB line protocol."""

import argparse
import json
import os
from pathlib import Path
from tempfile import NamedTemporaryFile

from compare_actuation_history import parse_history, read_history
from record_soak import UINT32_MAX


def tag(text):
    if not isinstance(text, str) or not text or len(text.encode()) > 128 or not text.isprintable():
        raise ValueError("Invalid line protocol tag")
    return text.replace("\\", "\\\\").replace(",", "\\,").replace("=", "\\=").replace(" ", "\\ ")


def export_history(source, destination, controller, selection):
    if destination.resolve() == source.resolve():
        raise ValueError("Export needs a separate output file")
    history = read_history(source)
    ticks, _, indexed = parse_history(history)
    controller = tag(controller)
    keys = list(dict.fromkeys(tuple(key) for key in selection))
    if not keys or any(key not in indexed for key in keys):
        raise ValueError("Choose an existing source and signal from the snapshot")
    epochs = [sample.get("epoch_s") for sample in history["samples"]]
    dated = [epoch for epoch in epochs if epoch is not None]
    if any(type(epoch) is not int or not 0 < epoch <= UINT32_MAX for epoch in dated):
        raise ValueError("Invalid observed epoch in live history")
    if len(set(dated)) != len(dated):
        raise ValueError("Repeated observed timestamp would overwrite points")
    counters = {"series": len(keys), "written_points": 0, "undated_samples": len(ticks) - len(dated),
                "missing_values_at_dated_samples": 0}
    temporary = None
    try:
        with NamedTemporaryFile("w", encoding="utf-8", newline="\n", dir=destination.parent,
                                prefix=".grova-history-", delete=False) as stream:
            temporary = Path(stream.name)
            for key in keys:
                series = indexed[key]
                prefix = (f"grova_history,controller={controller},signal={tag(key[1])},"
                          f"source={tag(key[0])},unit={tag(series['unit'])}")
                for tick, epoch, value in zip(ticks, epochs, series["values"]):
                    if epoch is None:
                        continue
                    if value is None:
                        counters["missing_values_at_dated_samples"] += 1
                        continue
                    stream.write(f"{prefix} value={value},uptime_ms={tick}i {epoch * 1_000_000_000}\n")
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
    parser.add_argument("--series", nargs=2, metavar=("SOURCE", "SIGNAL"), action="append", required=True)
    args = parser.parse_args()
    try:
        print(json.dumps(export_history(args.snapshot, args.output, args.controller, args.series)))
    except (OSError, ValueError) as error:
        parser.exit(1, f"{error}\n")


if __name__ == "__main__":
    main()

