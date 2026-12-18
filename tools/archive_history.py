"""Keep selected Founder live-history samples in a local SQLite archive."""

import argparse
from contextlib import closing, contextmanager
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
from record_soak import BOOT_SESSION_HEX, UINT32_MAX
from compare_actuation_history import (CUBE_ID, MAX_HISTORY_BYTES, MAX_SERIES, check_capture_identity, read_history,
                                       selected_dated_series, valid_sample_age, valid_sample_value)


APPLICATION_ID = 0x47524831  # GRH1
POINTS_VERSION = 3
SIZE_LIMIT_VERSION = 4
AGE_COLUMN = ("sample_age_ms INTEGER CHECK(sample_age_ms IS NULL OR "
              "(kind='sensor' AND value IS NOT NULL AND typeof(sample_age_ms)='integer' "
              "AND sample_age_ms BETWEEN 0 AND 9999))")


def archive_version(db):
    return db.execute("PRAGMA user_version").fetchone()[0]


def stored_identity(cube, boot):
    if cube is None and boot is None:
        return None
    return check_capture_identity({"capture": {"cube_id": cube, "boot_session_id": boot}})


def validate_controller(controller):
    if not isinstance(controller, str) or not controller or not controller.isprintable() or len(controller.encode()) > 128:
        raise ValueError("Invalid controller label")


def validate_retention(days):
    if type(days) is not int or not 1 <= days <= 366:
        raise ValueError("Retention must be between 1 and 366 whole days")


def archive_settings(db, *, replacement_days=None):
    if (db.execute("PRAGMA application_id").fetchone()[0] != APPLICATION_ID or
            archive_version(db) not in (1, 2, POINTS_VERSION, SIZE_LIMIT_VERSION)):
        raise ValueError("Expected a supported GROVA history archive")
    row = db.execute("SELECT controller, days FROM settings WHERE id=1").fetchone()
    if row is None:
        raise ValueError("Missing archive settings")
    validate_controller(row[0])
    days = row[1] if replacement_days is None else replacement_days
    validate_retention(days)
    return row[0], days


def migrate_points(db):
    version = archive_version(db)
    if version == 1:
        db.execute(f"ALTER TABLE points ADD COLUMN {AGE_COLUMN}")
    if version < POINTS_VERSION:
        db.execute("ALTER TABLE points ADD COLUMN cube_id TEXT")
        db.execute("ALTER TABLE points ADD COLUMN boot_session_id TEXT")
        db.execute(f"PRAGMA user_version={POINTS_VERSION}")


def apply_page_limit(db, max_kib):
    if type(max_kib) is not int or not 0 <= max_kib < 2**63:
        raise ValueError("Archive size limit must be a nonnegative SQLite integer in KiB")
    if max_kib:
        page_size = db.execute("PRAGMA page_size").fetchone()[0]
        pages = max_kib * 1024 // page_size
        if pages < db.execute("PRAGMA page_count").fetchone()[0]:
            raise ValueError("Archive already exceeds the requested database size")
        if pages < db.execute("PRAGMA max_page_count").fetchone()[0]:
            actual = db.execute(f"PRAGMA max_page_count={pages}").fetchone()[0]
            if actual > pages:
                raise ValueError("SQLite could not enforce the requested database size")


def apply_saved_limit(db):
    if archive_version(db) == SIZE_LIMIT_VERSION:
        max_kib, = db.execute("SELECT max_kib FROM settings WHERE id=1").fetchone()
        apply_page_limit(db, max_kib)
        return max_kib
    return None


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


def point_columns(version):
    age = "sample_age_ms" if version >= 2 else "NULL"
    identity = "cube_id,boot_session_id" if version >= 3 else "NULL,NULL"
    return f"source,signal,epoch,uptime,kind,unit,value,{age},{identity}"


def validate_stored_point(source, signal, epoch, uptime, kind, unit, value, age, cube, boot):
    if not all(isinstance(field, str) and field for field in (source, signal, kind, unit)):
        raise ValueError("Invalid stored history series identity")
    if (type(uptime) is not int or not 0 <= uptime <= UINT32_MAX or type(epoch) is not int
            or not 0 < epoch <= UINT32_MAX or not valid_sample_value(value)
            or not valid_sample_age(age, value) or (age is not None and kind != "sensor")):
        raise ValueError("Invalid stored history measurement or timestamp")
    return stored_identity(cube, boot)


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
            with closing(sqlite3.connect(path.resolve().as_uri() + "?mode=ro", uri=True)) as source:
                # Pin validation and page copying to the same committed WAL snapshot.
                source.execute("BEGIN")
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


def export_window(path, selection, start, end, now, stream, *, cube_id=None, boot=None, output_format="jsonl",
                  max_bytes=None):
    if max_bytes is not None and (type(max_bytes) is not int or max_bytes < 0):
        raise ValueError("Export byte limit must be a nonnegative integer")
    if output_format not in ("jsonl", "influx"):
        raise ValueError("Expected jsonl or influx export format")
    if cube_id is not None and not CUBE_ID.fullmatch(cube_id):
        raise ValueError("Invalid export controller identity")
    if boot is not None and (cube_id is None or not BOOT_SESSION_HEX.fullmatch(boot)):
        raise ValueError("Select a controller identity and a valid boot session")
    keys = list(dict.fromkeys(tuple(pair) for pair in selection))
    if not keys or start is not None and end is not None and start >= end:
        raise ValueError("Select a series and a nonempty half-open time interval")
    with staged_export(path, stream) as pending:
        write_export_snapshot(path, keys, start, end, now, pending, cube_id, boot, output_format, max_bytes)


def write_export_snapshot(path, keys, start, end, now, stream, cube_id, boot, output_format, max_bytes=None):
    def emit(line):
        nonlocal max_bytes
        if max_bytes is not None:
            max_bytes -= len(line.encode("utf-8"))
            if max_bytes < 0:
                raise ValueError("History export exceeds the requested byte limit")
        stream.write(line)

    with closing(sqlite3.connect(path.resolve().as_uri() + "?mode=ro", uri=True)) as db:
        db.execute("BEGIN")
        controller, days = archive_settings(db)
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
            source, signal, epoch, uptime, kind, unit, value, age, _, _ = point
            if output_format == "influx":
                if value is not None:
                    prefix = series_prefix(controller, source, signal, unit)
                    emit(point_line(prefix, value, uptime, epoch, age, capture))
                continue
            record = {"controller": controller, "source": source, "signal": signal, "kind": kind,
                      "unit": unit, "epoch_s": epoch, "uptime_ms": uptime, "value": value}
            if capture:
                record.update(capture)
            if age is not None:
                record.update(sample_age_ms=age, sampled_at_ms=(uptime - age) & 0xffffffff)
            emit(json.dumps(record, allow_nan=False, separators=(",", ":")) + "\n")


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
    commands.add_parser("prune", help="Apply the saved retention period").add_argument("archive", type=Path)
    backup = commands.add_parser("backup", help="Create a checked, retention-limited copy of an existing archive")
    backup.add_argument("archive", type=Path)
    backup.add_argument("destination", type=Path, help="New standalone SQLite archive")
    export = commands.add_parser("export", help="Write retained points in a half-open UTC window")
    export.add_argument("archive", type=Path)
    export.add_argument("--output", type=Path, help="Atomically replace this file with the completed export (default: stdout)")
    export.add_argument("--max-bytes", type=int, help="Cap the staged UTF-8 export including line feeds")
    export.add_argument("--format", choices=("jsonl", "influx"), default="jsonl",
                        help="Output JSON Lines (default) or local InfluxDB line protocol")
    export.add_argument("--series", nargs=2, action="append", required=True, metavar=("SOURCE", "SIGNAL"))
    export.add_argument("--cube-id", help="Select only points with this embedded controller ID")
    export.add_argument("--boot", help="Within --cube-id, select only points from this boot")
    export.add_argument("--from-epoch", type=int, help="Inclusive UTC epoch in seconds")
    export.add_argument("--until-epoch", type=int, help="Exclusive UTC epoch in seconds")
    args = parser.parse_args()
    now = int(time.time())
    try:
        if args.command == "export":
            export_window(args.archive, args.series, args.from_epoch, args.until_epoch, now, args.output or sys.stdout,
                          cube_id=args.cube_id, boot=args.boot, output_format=args.format, max_bytes=args.max_bytes)
            return
        if args.command == "configure":
            report = configure(args.archive, args.controller, args.days, now, max_kib=args.max_kib)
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

