"""Common schema, snapshot and point checks for local GROVA history archives."""

from contextlib import closing, contextmanager
import sqlite3

from compare_actuation_history import check_capture_identity, valid_sample_age, valid_sample_value
from soak_schema import valid_uint32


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


def point_columns(version):
    age = "sample_age_ms" if version >= 2 else "NULL"
    identity = "cube_id,boot_session_id" if version >= 3 else "NULL,NULL"
    return f"source,signal,epoch,uptime,kind,unit,value,{age},{identity}"


def valid_capture_time(epoch, uptime):
    return valid_uint32(epoch) and epoch > 0 and valid_uint32(uptime)


def validate_stored_point(source, signal, epoch, uptime, kind, unit, value, age, cube, boot):
    if not all(isinstance(field, str) and field for field in (source, signal, kind, unit)):
        raise ValueError("Invalid stored history series identity")
    if (not valid_capture_time(epoch, uptime) or not valid_sample_value(value)
            or not valid_sample_age(age, value) or (age is not None and kind != "sensor")):
        raise ValueError("Invalid stored history measurement or timestamp")
    return stored_identity(cube, boot)


@contextmanager
def read_snapshot(path):
    """Pin reads to one committed version without creating a missing database."""
    with closing(sqlite3.connect(path.resolve().as_uri() + "?mode=ro", uri=True)) as db:
        db.execute("BEGIN")
        yield db


def selected_points(db, keys, first, stop, cube_id=None, boot=None):
    """Stream validated points in selection order, then by UTC capture time."""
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
    try:
        if len(keys) > 1:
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
        query = f"SELECT {point_columns(version)} FROM {table} WHERE {filters} ORDER BY {order}"
        with closing(db.execute(query, parameters)) as points:
            for point in points:
                yield point, validate_stored_point(*point)
    finally:
        if len(keys) > 1:
            db.execute("DROP TABLE temp.selected")
