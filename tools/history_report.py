"""Report UTC daily/weekly archive statistics or compare completed private cycle journals."""

import argparse
from bisect import bisect_right
from contextlib import closing
import json
from pathlib import Path
import sqlite3
import time

from cycle_journal import connect
from history_storage import POINTS_VERSION, archive_settings, archive_version, read_snapshot, selected_points
from journal_validation import journal_details
from soak_schema import CUBE_ID


DAY = 86400
INTERVALS = {"day": DAY, "week": 7 * DAY}
CLIMATE = {"climate.temperature_c": ("temperature", "C"), "climate.humidity_pct": ("humidity", "%")}


def empty_stats():
    return dict(count=0, missing=0, min=None, max=None, mean=None)


def add_value(stats, value):
    if value is None:
        stats["missing"] += 1
        return
    stats["count"] += 1
    if stats["count"] == 1:
        stats.update(min=value, max=value, mean=value)
    else:
        stats["min"] = min(stats["min"], value)
        stats["max"] = max(stats["max"], value)
        stats["mean"] += (value - stats["mean"]) / stats["count"]


def retained_from(db, now):
    _, days = archive_settings(db)
    if archive_version(db) < POINTS_VERSION:
        raise ValueError("Select an archive with recorded board identities (format 3 or later)")
    return max(0, now - days * DAY)


def period_report(archive, cube, selection, now, *, interval="day", start=None, until=None):
    if not isinstance(cube, str) or not CUBE_ID.fullmatch(cube):
        raise ValueError("Select one physical board")
    keys = list(dict.fromkeys(tuple(pair) for pair in selection))
    if not keys or interval not in INTERVALS:
        raise ValueError("Select at least one series and a daily or weekly interval")
    step = INTERVALS[interval]

    def boundary(epoch):
        # Epoch zero was Thursday. Weeks start on Monday at 00:00 UTC.
        return epoch - (epoch + 3 * DAY) % step

    with read_snapshot(archive) as db:
        cutoff = retained_from(db, now)
        first = max(cutoff, start if start is not None else cutoff)
        stop = min(now + 1, until if until is not None else now + 1)
        if first >= stop:
            raise ValueError("Choose a nonempty interval within the saved retention period")
        readings = {key: {} for key in keys}
        units = {}
        for point, _ in selected_points(db, keys, first, stop, cube):
            source, signal, epoch, _, kind, unit, value, *_ = point
            key = source, signal
            if units.setdefault(key, (kind, unit)) != (kind, unit):
                raise ValueError("A series changed kind or unit within the selected interval")
            bucket = boundary(epoch)
            if bucket not in readings[key]:
                readings[key][bucket] = empty_stats()
            add_value(readings[key][bucket], value)

    series = []
    for key, buckets in readings.items():
        kind, unit = units.get(key, (None, None))
        # Include periods with no rows between readings. Retain explicitly requested edges.
        left = boundary(first) if start is not None else min(buckets, default=boundary(first))
        right = boundary(stop - 1) if until is not None else max(buckets, default=boundary(stop - 1))
        periods = [dict(start_epoch_s=t, **buckets.get(t, empty_stats())) for t in range(left, right + 1, step)]
        series.append(dict(source=key[0], signal=key[1], kind=kind, unit=unit, periods=periods))
    return dict(type="periods", interval=interval, from_epoch_s=first, until_epoch_s=stop, series=series)


def read_cycle(db, path, keys, cutoff, now):
    with closing(connect(path)) as journal:
        details = journal_details(journal)
    first, end, cube = details["start"], details["end"], details["cube_id"]
    if end is None or end > now or not cube:
        raise ValueError("Use a completed journal pinned to a board, with an end time no later than now")
    periods = details["phases"]
    starts = [period["start"] for period in periods]
    result = dict(start=first, end=end, duration_s=end - first, watering_events=details["counts"]["watering"],
                  retention_clipped=first < cutoff, phases=periods)
    for row in [result, *periods]:
        row.update(temperature=empty_stats(), humidity=empty_stats())
    for point, _ in selected_points(db, keys, max(first, cutoff), end + 1, cube):
        _, signal, epoch, _, kind, unit, value, *_ = point
        field, expected = CLIMATE[signal]
        if kind != "sensor" or unit != expected:
            raise ValueError("Expected temperature in C and relative humidity in % from sensor series")
        if field == "humidity" and value is not None and not 0 <= value <= 100:
            raise ValueError("Invalid relative humidity")
        add_value(result[field], value)
        if periods:
            add_value(periods[bisect_right(starts, epoch) - 1][field], value)
    return result


def cycle_report(archive, journals, now, *, temperature_source, humidity_source):
    if not journals or not temperature_source.strip() or not humidity_source.strip():
        raise ValueError("Supply completed journals and exact temperature and humidity sources")
    keys = [(temperature_source, "climate.temperature_c"), (humidity_source, "climate.humidity_pct")]
    with read_snapshot(archive) as db:
        cutoff = retained_from(db, now)
        cycles = [read_cycle(db, path, keys, cutoff, now) for path in journals]
    reference = cycles[0]
    for cycle in cycles[1:]:
        delta = {key: cycle[key] - reference[key] for key in ("duration_s", "watering_events")}
        for field in ("temperature", "humidity"):
            a, b = reference[field]["mean"], cycle[field]["mean"]
            comparable = (a is not None and b is not None and
                          not reference["retention_clipped"] and not cycle["retention_clipped"])
            delta[field + "_mean"] = b - a if comparable else None
        cycle["difference_from_first"] = delta
    return dict(type="cycles", retained_from_epoch_s=cutoff, temperature_source=temperature_source,
                humidity_source=humidity_source, cycles=cycles)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    commands = parser.add_subparsers(dest="command", required=True)
    periods = commands.add_parser("periods", help="Summarize selected measurements per UTC day or week")
    cycles = commands.add_parser("cycles", help="Compare closed journals and their recorded phases")
    for command in (periods, cycles):
        command.add_argument("archive", type=Path)
        command.add_argument("--html", type=Path, help="Write a new standalone interactive HTML file instead of JSON")
    periods.add_argument("--cube-id", required=True)
    periods.add_argument("--series", nargs=2, action="append", required=True, metavar=("SOURCE", "SIGNAL"))
    periods.add_argument("--interval", choices=INTERVALS, default="day")
    periods.add_argument("--from-epoch", type=int, help="Inclusive Unix seconds")
    periods.add_argument("--until-epoch", type=int, help="Exclusive Unix seconds")
    cycles.add_argument("journals", nargs="+", type=Path, help="Baseline first")
    cycles.add_argument("--temperature-source", required=True)
    cycles.add_argument("--humidity-source", required=True)
    args = parser.parse_args()
    now = int(time.time())
    try:
        if args.command == "periods":
            result = period_report(args.archive, args.cube_id, args.series, now, interval=args.interval,
                                   start=args.from_epoch, until=args.until_epoch)
        else:
            result = cycle_report(args.archive, args.journals, now, temperature_source=args.temperature_source,
                                  humidity_source=args.humidity_source)
        if args.html:
            from history_report_html import write_html
            write_html(result, args.html)
        else:
            print(json.dumps(result, allow_nan=False))
    except (OSError, sqlite3.Error, ValueError, OverflowError) as error:
        parser.exit(1, f"{error}\n")


if __name__ == "__main__":
    main()
