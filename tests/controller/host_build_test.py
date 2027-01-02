"""Exercise cleanup without depending on a real filesystem lock."""

from pathlib import Path
import sys
import unittest
from unittest.mock import Mock, patch

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from host_build import build_directory, cleanup_test_directory


def locked(code):
    error = PermissionError()
    error.winerror = code
    return error


class HostBuildTest(unittest.TestCase):
    @patch("host_build.time.sleep")
    def test_transient_lock_and_wrapped_lock(self, sleep):
        wrapped = NotADirectoryError()
        wrapped.__context__ = locked(32)
        directory = Mock()
        directory.cleanup.side_effect = [locked(5), wrapped, locked(33), None]
        cleanup_test_directory(directory)
        self.assertEqual(directory.cleanup.call_count, 4)
        self.assertEqual(sleep.call_count, 3)

    @patch("host_build.time.sleep")
    def test_permanent_lock_and_unrelated_errors_propagate(self, sleep):
        for error, attempts in [(locked(5), 6), (locked(87), 1), (OSError(), 1)]:
            directory = Mock()
            directory.cleanup.side_effect = error
            with self.assertRaises(type(error)):
                cleanup_test_directory(directory)
            self.assertEqual(directory.cleanup.call_count, attempts)
        self.assertEqual(sleep.call_count, 5)

    def test_original_failure_propagates_after_cleanup(self):
        with self.assertRaisesRegex(RuntimeError, "test failed"):
            with build_directory("grova-cleanup-") as folder:
                (folder / "fixture").write_bytes(b"test")
                raise RuntimeError("test failed")
        self.assertFalse(folder.exists())


if __name__ == "__main__":
    unittest.main()
