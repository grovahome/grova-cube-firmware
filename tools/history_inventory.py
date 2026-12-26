"""Summarize a local GROVA history archive without changing its schema or retention."""

from history_storage import (apply_saved_limit, archive_settings, archive_version, point_columns,
                             read_snapshot, validate_stored_point)


def storage_usage(db, max_kib):
    # SQLite's logical page count includes committed WAL data, not the
    # separate cost of the WAL file. Free pages are already allocated.
    size = db.execute("PRAGMA page_size").fetchone()[0]
    pages = db.execute("PRAGMA page_count").fetchone()[0]
    free = db.execute("PRAGMA freelist_count").fetchone()[0]
    growth = db.execute("PRAGMA max_page_count").fetchone()[0] - pages if max_kib else None
    return dict(page_bytes=size, allocated_pages=pages, database_bytes=size * pages,
                reusable_pages=free, growth_pages=growth)


def inspect_archive(path, now):
    """Validate all stored rows in one snapshot and group only those eligible for export."""
    if type(now) is not int or now < 0:
        raise ValueError("Expected the current UTC epoch in whole seconds")
    series = {}
    with read_snapshot(path) as db:
        controller, days = archive_settings(db)
        version = archive_version(db)
        limit = apply_saved_limit(db)
        first = max(0, now - days * 86400)
        report = dict(controller=controller, archive_version=version, retention_days=days,
                      as_of_epoch_s=now, retained_from_epoch_s=first, storage=storage_usage(db, limit),
                      retained_points=0, expired_points=0, future_points=0)
        if limit is not None:
            report["max_kib"] = limit
        # Stream the table once, retaining one summary per distinct series.
        for point in db.execute(f"SELECT {point_columns(version)} FROM points"):
            capture = validate_stored_point(*point)
            source, signal, epoch, _, kind, unit, value, age, _, _ = point
            if epoch < first:
                report["expired_points"] += 1
                continue
            if epoch > now:
                report["future_points"] += 1
                continue
            report["retained_points"] += 1
            key = source, signal, kind, unit
            if key not in series:
                series[key] = dict(source=source, signal=signal, kind=kind, unit=unit,
                                   first_epoch_s=epoch, last_epoch_s=epoch, measured_points=0,
                                   missing_points=0, identified_points=0, timed_points=0)
            row = series[key]
            row["first_epoch_s"] = min(row["first_epoch_s"], epoch)
            row["last_epoch_s"] = max(row["last_epoch_s"], epoch)
            row["missing_points" if value is None else "measured_points"] += 1
            row["identified_points"] += capture is not None
            row["timed_points"] += age is not None
    report["series"] = [series[key] for key in sorted(series)]
    return report
