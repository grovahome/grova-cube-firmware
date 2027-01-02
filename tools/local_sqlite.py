"""Publish a complete private SQLite file without replacing a live database."""

from contextlib import contextmanager
import os

from local_files import new_private_file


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
    with new_private_file(destination) as pending:
        yield pending
        check_destination()
