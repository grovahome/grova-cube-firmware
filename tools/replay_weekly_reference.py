"""Recompute a Founder weekly temperature reference and score completed intervals offline."""

import argparse
import json
from pathlib import Path
from statistics import fmean

from founder_sensor_contract import SIGNALS, unique_fields

SIGNAL = "climate.temperature_c"
INTERVAL = 1800
PER_DAY = 48
DAYS = 6
MIN_DAYS = 3
MIN_VALID = 48
MAX_BYTES = 192 * 1024
# Weekly bucket statistics have three decimal places. Allow for serialization
# of the higher precision reported reference as well.
TOLERANCE = 0.00051


def count(value, limit=0xffffffff):
    return type(value) is int and 0 <= value <= limit


def temperature(value):
    _, low, high = SIGNALS[SIGNAL]
    return type(value) in (int, float) and low <= value <= high


def check_series(data, source):
    if (not isinstance(data, dict) or data.get("available") is not True or
            not isinstance(source, str) or not source.strip() or data.get("source") != source or
            data.get("signal") != SIGNAL or data.get("unit") != "C" or
            data.get("interval_s") != INTERVAL or data.get("capacity") != 336 or
            not count(data.get("omitted_samples"), 0)):
        raise ValueError("Expected an available weekly Celsius series for the selected source without omissions")
    rows = data.get("buckets")
    if not isinstance(rows, list) or not 1 <= len(rows) <= 336:
        raise ValueError("Expected 1 to 336 half-hour buckets")
    for index, row in enumerate(rows):
        if (not isinstance(row, dict) or not count(row.get("uptime_ms")) or
                not count(row.get("epoch_s")) or type(row.get("time_consistent")) is not bool or
                not count(row.get("captures"), 60) or not count(row.get("valid"), row["captures"])):
            raise ValueError(f"Invalid timestamp or sample count in bucket {index}")
        if index and (row["uptime_ms"] - rows[index-1]["uptime_ms"]) % (1 << 32) != INTERVAL * 1000:
            raise ValueError(f"Nonconsecutive uptime in bucket {index}")
        if row["time_consistent"] and not row["epoch_s"]:
            raise ValueError(f"Missing UTC time in bucket {index}")
        values = [row.get(key) for key in ("minimum", "mean", "maximum")]
        if row["valid"]:
            if not all(map(temperature, values)) or values != sorted(values):
                raise ValueError(f"Invalid temperature statistics in bucket {index}")
        elif any(value is not None for value in values):
            raise ValueError(f"Unexpected statistics for empty bucket {index}")
    return rows


def prior_means(rows, index):
    anchor = rows[index]["epoch_s"]
    means = {}
    for days in range(1, min(index // PER_DAY, DAYS) + 1):
        row = rows[index - days * PER_DAY]
        if (row["time_consistent"] and row["valid"] >= MIN_VALID and
                abs(row["epoch_s"] - (anchor - days * 86400)) <= 1):
            means[days] = row["mean"]
    return means


def verify_current(rows, report):
    anchor = rows[-1]
    if (not isinstance(report, dict) or not anchor["time_consistent"] or
            not count(report.get("interval_start_epoch_s")) or
            report.get("interval_start_epoch_s") != anchor["epoch_s"]):
        raise ValueError("A weekly report with a confirmed current interval is required")
    days = prior_means(rows, len(rows)-1)
    enough = len(days) >= MIN_DAYS
    fields = {"days_expected": DAYS, "days_required": MIN_DAYS,
              "samples_required_per_day": MIN_VALID, "qualified_days": len(days)}
    score = report.get("coverage_score")
    if (any(not count(report.get(k)) or report[k] != v for k, v in fields.items()) or
            type(score) not in (int, float) or not 0 <= score <= 1 or
            abs(score - len(days)/DAYS) > 1e-7 or
            report.get("reason") != ("available" if enough else "insufficient_days")):
        raise ValueError("Reported qualification differs from retained buckets")
    value = report.get("reference_c")
    if ("reference_c" not in report or (not enough and value is not None) or
            (enough and (not temperature(value) or abs(value - fmean(days.values())) > TOLERANCE))):
        raise ValueError("Reported reference differs from retained buckets")
    return {"interval_start_epoch_s": anchor["epoch_s"], "day_offsets": sorted(days),
            "reference_c": value, "coverage_score": score}


def metrics(errors):
    return {"intervals": len(errors), "bias_c": fmean(errors) if errors else None,
            "mae_c": fmean(map(abs, errors)) if errors else None}


def replay(data, source):
    rows = check_series(data, source)
    current = verify_current(rows, data.get("temperature_reference"))
    errors, paired, previous = [], [], []
    # No current bucket or later measurement can train or score an earlier interval.
    for index, target in enumerate(rows[:-1]):
        if not target["time_consistent"] or target["valid"] < MIN_VALID:
            continue
        days = prior_means(rows, index)
        if len(days) < MIN_DAYS:
            continue
        errors.append(fmean(days.values()) - target["mean"])
        if 1 in days:
            paired.append(errors[-1])
            previous.append(days[1] - target["mean"])
    return {"source": source, "current": current, "completed_buckets": len(rows)-1,
            "reference": metrics(errors), "paired_reference": metrics(paired),
            "paired_previous_day": metrics(previous)}


def load(path):
    with path.open("rb") as stream:
        raw = stream.read(MAX_BYTES + 1)
    if len(raw) > MAX_BYTES:
        raise ValueError("Weekly response exceeds 192 KiB")
    return json.loads(raw.decode("utf-8-sig"), object_pairs_hook=unique_fields)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("response", type=Path)
    parser.add_argument("--source", required=True)
    args = parser.parse_args()
    try:
        print(json.dumps(replay(load(args.response), args.source), indent=2, allow_nan=False))
    except (OSError, ValueError, RecursionError) as exc:
        parser.error(str(exc))
