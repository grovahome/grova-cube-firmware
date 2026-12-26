"""Keep selected Founder live-history samples in a local SQLite archive."""

import argparse
from contextlib import closing, contextmanager
import csv
from http.client import HTTPException
import json
import os
from pathlib import Path
import sqlite3
from shutil import copyfileobj
from tempfile import NamedTemporaryFile, SpooledTemporaryFile, TemporaryDirectory
import sys
import time

from check_ota import IDENTIFIED_HISTORY_PATH, request_json
from export_history_influx import point_line, series_prefix
from record_soak import BOOT_SESSION_HEX
from compare_actuation_history import (CUBE_ID, MAX_HISTORY_BYTES, MAX_SERIES, check_capture_identity, read_history,
                                       selected_dated_series)
from history_inventory import inspect_archive
from history_storage import (AGE_COLUMN, APPLICATION_ID, POINTS_VERSION, SIZE_LIMIT_VERSION, apply_page_limit,
                             apply_saved_limit, archive_settings, archive_version, migrate_points, point_columns,
                             read_snapshot, validate_controller, validate_retention, validate_stored_point)


EXPORT_FORMATS = ("jsonl", "influx", "csv")
CSV_FIELDS = ("controller", "source", "signal", "kind", "unit", "epoch_s", "uptime_ms", "value",
              "cube_id", "boot_session_id", "sample_age_ms", "sampled_at_ms")


def configure(path, controller, days, now, *, max_kib=None):
    validate_controller(controller)
    validate_retention(days)
    with closing(sqlite3.connect(path)) as db, db:
        db.execute("BEGIN IMMEDIATE")
        if not db.execute("PRAGMA application_id").fetchone()[0] and not db.execute(
                "SELECT 1 FROM sqlite_schema LIMIT 1").fetchone() and not db.execute("PRAGMA user_version").fetchone()[0]:
            db.execute(f"PRAGMA application_id={APPLICATION_ID}")
            db.execute(f"PRAGMA user_version={POINTS_VERSION}")
            db.execute("CREATE TABLE settings(id INTEGER PRIMARY KEY CHECK(id=1),controller TEXT NOT NULL,"
                       "days INTEGER NOT NULL)")
            db.execute("CREATE TABLE points(epoch INTEGER NOT NULL,source TEXT NOT NULL,signal TEXT NOT NULL,"
                       "unit TEXT NOT NULL,kind TEXT NOT NULL,uptime INTEGER NOT NULL,value REAL,"
                       f"{AGE_COLUMN}, cube_id TEXT, boot_session_id TEXT, PRIMARY KEY(epoch, source, signal)) WITHOUT ROWID")
            db.execute("INSERT INTO settings VALUES(1,?,?)", (controller, days))
        else:
            original, _ = archive_settings(db, replacement_days=days)
            if controller != original:
                raise ValueError("Controller label differs from the archive")
        if max_kib is None:
            max_kib = apply_saved_limit(db)
        else:
            apply_page_limit(db, max_kib)
            if archive_version(db) < SIZE_LIMIT_VERSION:
                migrate_points(db)
                db.execute("ALTER TABLE settings ADD COLUMN max_kib INTEGER NOT NULL DEFAULT 0")
                db.execute(f"PRAGMA user_version={SIZE_LIMIT_VERSION}")
            db.execute("UPDATE settings SET max_kib=? WHERE id=1", (max_kib,))
        db.execute("UPDATE settings SET days=? WHERE id=1", (days,))
        removed = expire(db, days, now)
    report = {"controller": controller, "retention_days": days, "expired_points": removed}
    if max_kib is not None:
        report["max_kib"] = max_kib
    return report


def expire(db, days, now):
    return db.execute("DELETE FROM points WHERE epoch < ?", (now - days * 86400,)).rowcount


def open_existing(path):
    return sqlite3.connect(path.resolve().as_uri() + "?mode=rw", uri=True)


def prune(path, now):
    with closing(open_existing(path)) as db, db:
        db.execute("BEGIN IMMEDIATE")
        controller, days = archive_settings(db)
        apply_saved_limit(db)
        return {"controller": controller, "retention_days": days, "expired_points": expire(db, days, now)}


def ingest(path, snapshot, controller, selection, now, *, cube_id=None, boot=None):
    return ingest_history(path, read_history(snapshot), controller, selection, now, cube_id=cube_id, boot=boot)


def pull(path, origin, cube_id, selection, boot=None, *, sample_ages=False):
    if not sample_ages:
        history = request_json(origin, IDENTIFIED_HISTORY_PATH, MAX_HISTORY_BYTES)
        counts = ingest_history(path, history, cube_id, selection, int(time.time()), cube_id=cube_id, boot=boot)
        return {**counts, "cube_id": cube_id, "boot_session_id": history["capture"]["boot_session_id"]}

    keys = list(dict.fromkeys(tuple(key) for key in selection))
    if not 1 <= len(keys) <= MAX_SERIES:
        raise ValueError(f"Choose between 1 and {MAX_SERIES} exact sensor series to pull measured ages")
    batches = []
    observed = {}
    predecessors, successors = {}, {}
    for source, signal in keys:
        history = request_json(origin, IDENTIFIED_HISTORY_PATH, 24 * 1024, history_series=(source, signal))
        capture = check_capture_identity(history, cube_id, boot)
        boot = capture["boot_session_id"]
        rows = history.get("series")
        if (not isinstance(rows, list) or len(rows) != 1 or not isinstance(rows[0], dict) or
                (rows[0].get("source"), rows[0].get("signal"), rows[0].get("kind")) != (source, signal, "sensor") or
                "sample_age_ms" not in rows[0]):
            raise ValueError("Expected the requested sensor series with measured ages")
        ticks, epochs, selected = selected_dated_series(history, [(source, signal)])
        for tick, epoch in zip(ticks, epochs):
            if observed.setdefault(tick, epoch) != epoch:
                raise ValueError("Conflicting observed timestamp for a shared capture")
        # Every exact series uses the same ring. Windows can shift between
        # reads, but adjacent captures must agree wherever they overlap.
        for left, right in zip(ticks, ticks[1:]):
            if successors.setdefault(left, right) != right or predecessors.setdefault(right, left) != left:
                raise ValueError("Conflicting capture sequence in measured-age histories")
        batches.append((selected[0], ticks, epochs))
    dated = [epoch for epoch in observed.values() if epoch is not None]
    if len(set(dated)) != len(dated):
        raise ValueError("Repeated observed timestamp across distinct capture uptimes")
    counts = store_series(path, cube_id, int(time.time()), capture, batches, len(observed) - len(dated))
    return {**counts, **capture}


def ingest_history(path, history, controller, selection, now, *, cube_id, boot):
    capture = check_capture_identity(history, cube_id, boot)
    ticks, epochs, selected = selected_dated_series(history, selection)
    batches = [(row, ticks, epochs) for row in selected]
    return store_series(path, controller, now, capture, batches, epochs.count(None))


def store_series(path, controller, now, capture, batches, undated):
    provenance = (capture["cube_id"], capture["boot_session_id"]) if capture else (None, None)
    counts = {"inserted": 0, "existing": 0, "timing_added": 0, "outside_retention": 0, "undated_samples": undated}
    with closing(open_existing(path)) as db, db:
        db.execute("BEGIN IMMEDIATE")
        label, days = archive_settings(db)
        if label != controller:
            raise ValueError("Controller label differs from the archive")
        apply_saved_limit(db)
        migrate_points(db)
        counts["expired_points"] = expire(db, days, now)
        checked_captures = set()
        for row, ticks, epochs in batches:
            ages = row.get("sample_age_ms", [None] * len(ticks))
            for epoch, tick, value, age in zip(epochs, ticks, row["values"], ages):
                if epoch is None:
                    continue
                if epoch < now - days * 86400:
                    counts["outside_retention"] += 1
                    continue
                if epoch > now:
                    raise ValueError("Observed history timestamp is in the future")
                # The point key includes the source and signal. A later pull
                # of a different series can otherwise hide a clock rollback.
                # Probe the primary key's epoch prefix once per capture.
                if capture and (epoch, tick) not in checked_captures:
                    if db.execute("SELECT 1 FROM points WHERE epoch=? AND cube_id=? AND boot_session_id=? "
                                  "AND uptime IS NOT ? LIMIT 1", (epoch, *provenance, tick)).fetchone():
                        raise ValueError("Conflicting timestamp across distinct capture uptimes in one boot")
                    checked_captures.add((epoch, tick))
                if type(value) is int:
                    # Bind the REAL column directly, including exact values beyond SQLite's signed integer range.
                    measurement = float(value)
                    if measurement != value:
                        raise ValueError("Integer measurement cannot be stored exactly as a SQLite REAL")
                    value = measurement
                point = (epoch, row["source"], row["signal"], row["unit"], row["kind"], tick, value, age)
                inserted = db.execute("INSERT INTO points VALUES(?,?,?,?,?,?,?,?,?,?) "
                                      "ON CONFLICT(epoch,source,signal) DO NOTHING", (*point, *provenance)).rowcount
                if inserted:
                    counts["inserted"] += 1
                else:
                    existing = db.execute("SELECT unit,kind,uptime,value,sample_age_ms,cube_id,boot_session_id FROM points "
                                          "WHERE epoch=? AND source=? AND signal=?", point[:3]).fetchone()
                    unit, kind, uptime, stored_value, stored_age, cube, boot = existing
                    prior_capture = validate_stored_point(row["source"], row["signal"], epoch, uptime,
                                                          kind, unit, stored_value, stored_age, cube, boot)
                    if capture and prior_capture and prior_capture != capture:
                        raise ValueError("Conflicting controller or boot identity for an existing sample")
                    if existing[:4] != point[3:-1] or (stored_age is not None and age is not None and stored_age != age):
                        raise ValueError("Conflicting sample for an existing source, signal and timestamp")
                    if stored_age is None and age is not None:
                        if prior_capture and not capture:
                            raise ValueError("Timing enrichment requires the stored controller and boot identity")
                        db.execute("UPDATE points SET sample_age_ms=? WHERE epoch=? AND source=? AND signal=?",
                                   (age, *point[:3]))
                        counts["timing_added"] += 1
                    counts["existing"] += 1
    return counts


def sqlite_files(path):
    database = path.resolve()
    return [database.with_name(database.name + suffix) for suffix in ("", "-wal", "-shm", "-journal")]


def backup_archive(path, destination, now):
    """Publish a consistent, independently readable archive with its saved retention applied."""
    if destination.resolve() in sqlite_files(path):
        raise ValueError("Backup needs a file separate from the archive and its SQLite sidecars")
    def check_destination():
        if os.path.lexists(destination) or any(os.path.lexists(item) for item in sqlite_files(destination)[1:]):
            raise ValueError("Choose a new backup path without existing SQLite sidecars")
    check_destination()
    with TemporaryDirectory(prefix=".grova-backup-", dir=destination.parent) as directory:
        pending = Path(directory) / "archive.sqlite"
        with closing(sqlite3.connect(pending)) as copy:
            with read_snapshot(path) as source:
                # Pin validation and page copying to the same committed WAL snapshot.
                archive_settings(source)
                apply_saved_limit(source)
                source.backup(copy, pages=128)
            # A WAL-mode source can be active. Publish one standalone database file.
            copy.execute("PRAGMA journal_mode=DELETE")
            controller, days = archive_settings(copy)
            max_kib = apply_saved_limit(copy)
            with copy:
                removed = expire(copy, days, now)
            # Rebuild even if this invocation removed nothing: old free pages can contain expired data.
            copy.execute("VACUUM")
            if copy.execute("PRAGMA integrity_check(1)").fetchone() != ("ok",):
                raise ValueError("History backup failed SQLite integrity verification")
            count = 0
            for point in copy.execute(f"SELECT {point_columns(archive_version(copy))} FROM points"):
                validate_stored_point(*point)
                count += 1
            report = {"controller": controller, "archive_version": archive_version(copy), "retention_days": days,
                      "points": count, "expired_points": removed}
            if max_kib is not None:
                report["max_kib"] = max_kib
        check_destination()
        # Both publication operations fail if a concurrent publisher won the destination name.
        if os.name == "nt":
            os.rename(pending, destination)
        else:
            os.link(pending, destination)
        return report


@contextmanager
def staged_export(archive, destination):
    if isinstance(destination, Path):
        if destination.resolve() in sqlite_files(archive):
            raise ValueError("Export needs a file separate from the archive and its SQLite sidecars")
        pending = NamedTemporaryFile("w", encoding="utf-8", newline="\n", dir=destination.parent,
                                     prefix=".grova-export-", delete=False)
        temporary = Path(pending.name)
        try:
            with pending:
                yield pending
                pending.flush()
                os.fsync(pending.fileno())
            os.replace(temporary, destination)
        finally:
            temporary.unlink(missing_ok=True)
    else:
        # Release the archive snapshot before delivering to a potentially slow pipe.
        with SpooledTemporaryFile(mode="w+", encoding="utf-8", newline="\n", max_size=64 * 1024) as pending:
            yield pending
            pending.seek(0)
            copyfileobj(pending, destination, length=16 * 1024)


class ExportStream:
    """Apply one UTF-8 byte budget to every staged write, including the CSV header."""

    def __init__(self, stream, remaining):
        self.stream = stream
        self.remaining = remaining

    def write(self, text):
        if self.remaining is not None:
            self.remaining -= len(text.encode("utf-8"))
            if self.remaining < 0:
                raise ValueError("History export exceeds the requested byte limit")
        return self.stream.write(text)


def csv_cell(value):
    # Quoting alone does not stop spreadsheets from evaluating formula-like
    # labels. Leave negative numeric measurements as numbers.
    if isinstance(value, str) and value.lstrip().startswith(("=", "+", "-", "@")):
        return "'" + value
    return value


def export_window(path, selection, start, end, now, stream, *, cube_id=None, boot=None, output_format="jsonl",
                  max_bytes=None, controller_alias=None):
    if max_bytes is not None and (type(max_bytes) is not int or max_bytes < 0):
        raise ValueError("Export byte limit must be a nonnegative integer")
    if output_format not in EXPORT_FORMATS:
        raise ValueError("Expected jsonl, influx or csv export format")
    if cube_id is not None and not CUBE_ID.fullmatch(cube_id):
        raise ValueError("Invalid export controller identity")
    if boot is not None and (cube_id is None or not BOOT_SESSION_HEX.fullmatch(boot)):
        raise ValueError("Select a controller identity and a valid boot session")
    if controller_alias is not None:
        validate_controller(controller_alias)
        if not controller_alias.strip():
            raise ValueError("Supply a nonblank controller alias")
    keys = list(dict.fromkeys(tuple(pair) for pair in selection))
    if not keys or start is not None and end is not None and start >= end:
        raise ValueError("Select a series and a nonempty half-open time interval")
    with staged_export(path, stream) as pending:
        write_export_snapshot(path, keys, start, end, now, ExportStream(pending, max_bytes),
                              cube_id, boot, output_format, controller_alias)


def write_export_snapshot(path, keys, start, end, now, output, cube_id, boot, output_format, controller_alias):
    csv_rows = None
    with read_snapshot(path) as db:
        controller, days = archive_settings(db)
        if controller_alias is not None:
            controller = controller_alias
        first = max(start if start is not None else 0, now - days * 86400)
        stop = min(end if end is not None else now + 1, now + 1)
        version = archive_version(db)
        if cube_id is not None and version < POINTS_VERSION:
            return  # Legacy archives contain no identified samples.
        table = "points"
        filters = "epoch>=? AND epoch<?"
        order = "epoch"
        parameters = [first, stop]
        if len(keys) == 1:
            filters += " AND source=? AND signal=?"
            parameters.extend(keys[0])
        else:
            db.execute("CREATE TEMP TABLE selected(source TEXT,signal TEXT,position INTEGER,"
                       "PRIMARY KEY(source,signal)) WITHOUT ROWID")
            db.executemany("INSERT INTO selected VALUES(?,?,?)",
                           ((source, signal, i) for i, (source, signal) in enumerate(keys)))
            # Scan the time range once; probe the temporary selection for each point.
            table = "points CROSS JOIN selected USING(source,signal)"
            order = "position,epoch"
        if cube_id is not None:
            filters += " AND cube_id=?"
            parameters.append(cube_id)
        if boot is not None:
            filters += " AND boot_session_id=?"
            parameters.append(boot)
        points = db.execute(f"SELECT {point_columns(version)} FROM {table} WHERE {filters} ORDER BY {order}", parameters)
        for point in points:
            capture = validate_stored_point(*point)
            # Filter and validate the recorded identity before omitting it from every format.
            if controller_alias is not None:
                capture = None
            source, signal, epoch, uptime, kind, unit, value, age, _, _ = point
            if output_format == "influx":
                if value is not None:
                    prefix = series_prefix(controller, source, signal, unit)
                    output.write(point_line(prefix, value, uptime, epoch, age, capture))
                continue
            record = {"controller": controller, "source": source, "signal": signal, "kind": kind,
                      "unit": unit, "epoch_s": epoch, "uptime_ms": uptime, "value": value}
            if capture:
                record.update(capture)
            if age is not None:
                record.update(sample_age_ms=age, sampled_at_ms=(uptime - age) & 0xffffffff)
            if output_format == "csv":
                # Defer the header so an empty result stays a zero-byte export.
                if csv_rows is None:
                    csv_rows = csv.writer(output, lineterminator="\n", quoting=csv.QUOTE_NONNUMERIC)
                    csv_rows.writerow(CSV_FIELDS)
                csv_rows.writerow(csv_cell(record.get(field)) for field in CSV_FIELDS)
            else:
                output.write(json.dumps(record, allow_nan=False, separators=(",", ":")) + "\n")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    commands = parser.add_subparsers(dest="command", required=True)
    setup = commands.add_parser("configure", help="Create an archive or update its retention and expire older points")
    setup.add_argument("archive", type=Path)
    setup.add_argument("--controller", required=True)
    setup.add_argument("--days", type=int, required=True)
    setup.add_argument("--max-kib", type=int, help="Limit the SQLite database file in KiB (0 removes the limit)")
    add = commands.add_parser("ingest", help="Import selected series from a saved live snapshot")
    add.add_argument("archive", type=Path)
    add.add_argument("snapshot", type=Path)
    add.add_argument("--controller", required=True)
    add.add_argument("--expect-cube-id", help="Require this embedded controller identity")
    add.add_argument("--expect-boot", help="Require this embedded boot session")
    add.add_argument("--series", nargs=2, action="append", required=True, metavar=("SOURCE", "SIGNAL"))
    live = commands.add_parser("pull", help="Fetch one identified live snapshot and archive the selected series")
    live.add_argument("archive", type=Path)
    live.add_argument("origin", help="Controller HTTP origin")
    live.add_argument("--cube-id", required=True, help="Expected board ID and configured archive label")
    live.add_argument("--sample-ages", action="store_true", help="Request measured sample ages for each exact sensor series")
    live.add_argument("--expect-boot", help="Require this embedded boot session")
    live.add_argument("--series", nargs=2, action="append", required=True, metavar=("SOURCE", "SIGNAL"))
    inspect = commands.add_parser("inspect", help="Show retained series, gaps and SQLite space without modifying data")
    inspect.add_argument("archive", type=Path)
    commands.add_parser("prune", help="Apply the saved retention period").add_argument("archive", type=Path)
    backup = commands.add_parser("backup", help="Create a checked, retention-limited copy of an existing archive")
    backup.add_argument("archive", type=Path)
    backup.add_argument("destination", type=Path, help="New standalone SQLite archive")
    export = commands.add_parser("export", help="Write retained points in a half-open UTC window")
    export.add_argument("archive", type=Path)
    export.add_argument("--output", type=Path, help="Atomically replace this file with the completed export (default: stdout)")
    export.add_argument("--max-bytes", type=int, help="Cap the staged UTF-8 export including line feeds")
    export.add_argument("--format", choices=EXPORT_FORMATS, default="jsonl",
                        help="Output JSON Lines (default), local InfluxDB line protocol or UTF-8 CSV")
    export.add_argument("--series", nargs=2, action="append", required=True, metavar=("SOURCE", "SIGNAL"))
    export.add_argument("--cube-id", help="Select only points with this embedded controller ID")
    export.add_argument("--boot", help="Within --cube-id, select only points from this boot")
    export.add_argument("--controller-alias", metavar="LABEL",
                        help="Replace the archive label and omit recorded cube and boot IDs in this export")
    export.add_argument("--from-epoch", type=int, help="Inclusive UTC epoch in seconds")
    export.add_argument("--until-epoch", type=int, help="Exclusive UTC epoch in seconds")
    args = parser.parse_args()
    now = int(time.time())
    try:
        if args.command == "export":
            export_window(args.archive, args.series, args.from_epoch, args.until_epoch, now, args.output or sys.stdout,
                          cube_id=args.cube_id, boot=args.boot, output_format=args.format, max_bytes=args.max_bytes,
                          controller_alias=args.controller_alias)
            return
        if args.command == "configure":
            report = configure(args.archive, args.controller, args.days, now, max_kib=args.max_kib)
        elif args.command == "inspect":
            report = inspect_archive(args.archive, now)
        elif args.command == "backup":
            report = backup_archive(args.archive, args.destination, now)
        elif args.command == "pull":
            report = pull(args.archive, args.origin, args.cube_id, args.series, args.expect_boot, sample_ages=args.sample_ages)
        elif args.command == "ingest":
            report = ingest(args.archive, args.snapshot, args.controller, args.series, now,
                            cube_id=args.expect_cube_id, boot=args.expect_boot)
        else:
            report = prune(args.archive, now)
        print(json.dumps(report))
    except (OSError, ValueError, HTTPException, sqlite3.Error) as error:
        parser.exit(1, f"{error}\n")


if __name__ == "__main__":
    main()

