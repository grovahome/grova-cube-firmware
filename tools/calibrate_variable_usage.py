"""Build an installation-specific rate curve from fixed-command meter observations."""

import argparse
import json
from pathlib import Path

from compare_actuation_history import SAMPLE_INTERVAL_MS, parse_history, read_history
from estimate_variable_usage import VARIABLE_PORTS, checked_curve, meter_delta, read_document


def calibrate(windows, port, unit):
    if port not in VARIABLE_PORTS or unit not in ("Wh", "mL"):
        raise ValueError("Choose a variable output and a Wh or mL meter")
    cube = None
    totals = {}
    intervals = {}
    modulus = 2**32
    for history, meter in windows:
        ticks, timeline, series = parse_history(history)
        measured = meter_delta(history, meter, port, unit, ticks)
        if cube is not None and meter["cube_id"] != cube:
            raise ValueError("Use observations from one Core and installed load")
        cube = meter["cube_id"]
        row = series.get((port, "actuation.percent"))
        if not row or row["kind"] != "output" or row["unit"] != "%":
            raise ValueError("Missing the selected output command series")
        duty = row["values"][0]
        if duty is None or not 0 <= duty <= 100 or any(value != duty for value in row["values"]):
            raise ValueError("Each calibration window needs a single known command percentage")
        if any(b - a > SAMPLE_INTERVAL_MS * 1.5 for a, b in zip(timeline, timeline[1:])):
            raise ValueError("A calibration window contains a capture gap")
        # Compare half-open intervals on the 32-bit uptime clock, including rollover.
        spans = [(ticks[0], ticks[-1])] if ticks[-1] > ticks[0] else [(ticks[0], modulus), (0, ticks[-1])]
        previous = intervals.setdefault(meter["boot_session_id"], [])
        if any(max(a, c) < min(b, d) for a, b in spans for c, d in previous):
            raise ValueError("Overlapping meter windows for the same boot")
        previous.extend(spans)
        amount, duration = totals.get(duty, (0, 0))
        totals[duty] = amount + measured, duration + timeline[-1]

    factor = 3_600_000 if unit == "Wh" else 1000
    points = [[duty, amount * factor / duration] for duty, (amount, duration) in sorted(totals.items())]
    curve = {"cube_id": cube, "port": port, "rate_unit": "W" if unit == "Wh" else "mL/s", "points": points}
    checked_curve(curve)
    return curve


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--port", choices=VARIABLE_PORTS, required=True)
    parser.add_argument("--unit", choices=("Wh", "mL"), required=True)
    parser.add_argument("--window", action="append", nargs=2, type=Path, metavar=("HISTORY", "METER"), required=True)
    args = parser.parse_args()
    try:
        windows = ((read_history(history), read_document(meter, "Meter record")) for history, meter in args.window)
        print(json.dumps(calibrate(windows, args.port, args.unit), indent=2, allow_nan=False))
    except (ValueError, OSError) as error:
        parser.exit(1, f"{error}\n")


if __name__ == "__main__":
    main()
