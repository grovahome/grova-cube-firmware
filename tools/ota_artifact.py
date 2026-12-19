"""Publish an offline OTA artifact only after its writer succeeds."""

from contextlib import contextmanager
import os
from pathlib import Path
from tempfile import TemporaryDirectory


@contextmanager
def new_artifact(destination, prefix):
    directory = destination.parent.resolve(strict=True)
    target = directory / destination.name
    with TemporaryDirectory(prefix=prefix, dir=directory) as temporary:
        staged = Path(temporary) / "artifact"
        with staged.open("x+b") as stream:
            yield stream
        # The publication itself must fail if a competing writer won.
        if os.name == "nt":
            staged.rename(target)
        else:
            os.link(staged, target)
