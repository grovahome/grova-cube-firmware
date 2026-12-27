"""Publish a complete private SQLite file without replacing a live database."""

from contextlib import contextmanager
import os
from pathlib import Path
from tempfile import TemporaryDirectory


def sqlite_files(path):
    database = path.resolve()
    return [database.with_name(database.name + suffix) for suffix in ("", "-wal", "-shm", "-journal")]


@contextmanager
def new_database(destination, source=None):
    if source is not None and destination.resolve() in sqlite_files(source):
        raise ValueError("Choose a destination separate from the source database and its SQLite sidecars")

    def check_destination():
        if os.path.lexists(destination) or any(os.path.lexists(p) for p in sqlite_files(destination)[1:]):
            raise ValueError("Choose a new database path without existing SQLite sidecars")

    check_destination()
    with TemporaryDirectory(prefix=".grova-sqlite-", dir=destination.parent) as directory:
        pending = Path(directory) / "pending.sqlite"
        os.close(os.open(pending, os.O_CREAT | os.O_EXCL | os.O_WRONLY, 0o600))
        yield pending
        check_destination()
        # Both operations fail if a concurrent publisher won the destination name.
        if os.name == "nt":
            os.rename(pending, destination)
        else:
            os.link(pending, destination)
