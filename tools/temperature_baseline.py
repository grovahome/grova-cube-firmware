"""Compute a read-only seven-day temperature reference for one UTC half-hour."""

import argparse
from contextlib import closing
import json
from pathlib import Path
import re
import sqlite3
from statistics import fmean
import time

from archive_history import archive_settings, archive_version
from compare_actuation_history import MAX_SAMPLE_VALUE
from record_soak import BOOT_SESSION_HEX


DAY = 86400
WINDOW = 1800
BIN = 300
SLOT = 30
DAYS = 7
MIN_SLOTS = 8
MIN_DAYS = 3


def observed_block(db, cube, source, start, retained_from, now):
    # A capture may fall just outside the block although its measured sample lies inside.
    rows = db.execute("""
        SELECT epoch, value, sample_age_ms, boot_session_id FROM points
        WHERE epoch >= ? AND epoch < ? AND source = ? AND signal = 'climate.temperature_c'
          AND cube_id = ? AND kind = 'sensor' AND unit = 'C'
        ORDER BY epoch
    """, (max(start, retained_from), min(start + WINDOW + 10, now + 1), source, cube))
    slots = [[] for _ in range(WINDOW // SLOT)]
    for epoch, value, age, boot in rows:
        if (type(value) not in (float, int) or not -MAX_SAMPLE_VALUE <= value <= MAX_SAMPLE_VALUE or
                type(age) is not int or not 0 <= age < 10000 or
                not isinstance(boot, str) or not BOOT_SESSION_HEX.fullmatch(boot)):
            continue
        measured = epoch * 1000 - age
        offset = measured - start * 1000
        if measured >= retained_from * 1000 and 0 <= offset < WINDOW * 1000:
            slots[offset // (SLOT * 1000)].append(value)
    bins = []
    covered = 0
    for index in range(0, len(slots), BIN // SLOT):
        values = [fmean(slot) for slot in slots[index:index + BIN // SLOT] if slot]
        covered += len(values)
        if len(values) >= MIN_SLOTS:
            bins.append(fmean(values))
    return {"start_epoch": start, "observed_slots": covered, "qualified_bins": len(bins),
            "mean_c": fmean(bins) if len(bins) == WINDOW // BIN else None}


def day_blocks(path, cube, source, at, now, first_offset, last_offset):
    if not isinstance(cube, str) or not re.fullmatch(r"grova-core-[0-9A-Fa-f]{12}", cube):
        raise ValueError("Expected a physical Founder controller ID")
    if not isinstance(source, str) or not source.strip() or type(at) is not int or not DAYS * DAY <= at <= now:
        raise ValueError("Choose an exact source and a past or current evaluation time")
    anchor = at - at % WINDOW
    with closing(sqlite3.connect(path.resolve().as_uri() + "?mode=ro", uri=True)) as db:
        db.execute("BEGIN")
        _, retention_days = archive_settings(db)
        if archive_version(db) < 3:
            raise ValueError("This reference requires identified archive points from format 3")
        return [observed_block(db, cube, source, anchor + d * DAY, now - retention_days * DAY, now)
                for d in range(first_offset, last_offset + 1)]


def baseline(path, cube, source, at, now):
    days = day_blocks(path, cube, source, at, now, -DAYS, -1)
    anchor = at - at % WINDOW
    means = [day["mean_c"] for day in days if day["mean_c"] is not None]
    return {"cube_id": cube, "source": source, "signal": "climate.temperature_c", "unit": "C",
            "evaluation_epoch": at, "utc_block_start_epoch": anchor, "prior_days": days,
            "qualified_days": len(means), "required_days": MIN_DAYS, "coverage_score": len(means) / DAYS,
            "reference_c": fmean(means) if len(means) >= MIN_DAYS else None,
            "qualified_day_mean_range_c": [min(means), max(means)] if len(means) >= MIN_DAYS else None}


def evaluate(path, cube, source, at, now, count):
    """Score each completed block using only the preceding seven calendar days."""
    if type(count) is not int or not 1 <= count <= 31:
        raise ValueError("Choose between 1 and 31 completed daily blocks")
    if type(at) is not int or at - at % WINDOW + WINDOW > now:
        raise ValueError("The last evaluation block must be complete")
    blocks = day_blocks(path, cube, source, at, now, 1 - count - DAYS, 0)
    results, errors = [], []
    for i in range(DAYS, len(blocks)):
        prior = [day for day in blocks[i-DAYS:i] if day["mean_c"] is not None]
        reference = fmean(day["mean_c"] for day in prior) if len(prior) >= MIN_DAYS else None
        observed = blocks[i]["mean_c"]
        previous = blocks[i - 1]["mean_c"]
        error = None
        if observed is not None and reference is not None:
            error = reference - observed
            errors.append(error)
        results.append(dict(start_epoch=blocks[i]["start_epoch"], training_days=len(prior),
                            training_block_epochs=[day["start_epoch"] for day in prior],
                            previous_day_c=previous,
                            previous_day_error_c=previous - observed if previous is not None and observed is not None else None,
                            reference_c=reference, observed_c=observed, error_c=error,
                            observed_slots=blocks[i]["observed_slots"], qualified_bins=blocks[i]["qualified_bins"]))
    paired = [row for row in results if row["error_c"] is not None and row["previous_day_error_c"] is not None]
    comparison = {"scored_days": len(paired),
                  "reference_mae_c": fmean(abs(row["error_c"]) for row in paired) if paired else None,
                  "previous_day_mae_c": fmean(abs(row["previous_day_error_c"]) for row in paired) if paired else None}
    return dict(cube_id=cube, source=source, signal="climate.temperature_c", unit="C",
                requested_days=count, scored_days=len(errors), daily_blocks=results, paired_comparison=comparison,
                mean_error_c=fmean(errors) if errors else None,
                mean_absolute_error_c=fmean(map(abs, errors)) if errors else None,
                max_absolute_error_c=max(map(abs, errors)) if errors else None)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("archive", type=Path)
    parser.add_argument("--cube-id", required=True)
    parser.add_argument("--source", required=True)
    parser.add_argument("--at-epoch", type=int, help="Evaluation time in UTC epoch seconds (default now)")
    parser.add_argument("--evaluate-days", type=int, metavar="N",
                        help="Score N daily blocks ending at the selected half-hour (default last complete block)")
    args = parser.parse_args()
    now = int(time.time())
    try:
        at = args.at_epoch
        if args.evaluate_days is None:
            result = baseline(args.archive, args.cube_id, args.source, at if at is not None else now, now)
        else:
            result = evaluate(args.archive, args.cube_id, args.source, at if at is not None else now - WINDOW,
                              now, args.evaluate_days)
    except (OSError, ValueError, sqlite3.Error) as error:
        parser.error(str(error))
    print(json.dumps(result, indent=2, allow_nan=False))
