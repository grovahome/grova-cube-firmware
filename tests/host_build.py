"""Temporary build directories for native host tests."""

from contextlib import contextmanager
from pathlib import Path
import tempfile
import time


def cleanup_test_directory(directory):
    # Windows can keep a newly executed test binary open briefly after exit.
    for delay in (0.05, 0.10, 0.20, 0.40, 0.80):
        try:
            directory.cleanup()
            return
        except OSError as error:
            # Python 3.11 may retry a locked executable as a directory.
            lock = error.__context__ if isinstance(error, NotADirectoryError) else error
            if not isinstance(lock, PermissionError) or getattr(lock, "winerror", None) not in (5, 32, 33):
                raise
            time.sleep(delay)
    directory.cleanup()


@contextmanager
def build_directory(prefix):
    directory = tempfile.TemporaryDirectory(prefix=prefix)
    try:
        yield Path(directory.name)
    finally:
        cleanup_test_directory(directory)
