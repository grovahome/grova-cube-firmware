"""Publish a new, private local file only once its writer has finished."""

from contextlib import contextmanager
import os
from pathlib import Path
from tempfile import TemporaryDirectory


@contextmanager
def new_private_file(destination):
    parent = destination.parent.resolve(strict=True)
    target = parent / destination.name
    with TemporaryDirectory(prefix=".grova-pending-", dir=parent) as directory:
        pending = Path(directory) / "pending"
        os.close(os.open(pending, os.O_CREAT | os.O_EXCL | os.O_WRONLY, 0o600))
        yield pending
        # Neither operation replaces an existing name, including a concurrent writer's result.
        if os.name == "nt":
            os.rename(pending, target)
        else:
            os.link(pending, target)


def write_private_text(destination, text):
    with new_private_file(destination) as pending:
        with pending.open("w", encoding="utf-8", newline="\n") as stream:
            stream.write(text)
            stream.flush()
            os.fsync(stream.fileno())
