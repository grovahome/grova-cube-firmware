"Regression checks for PlatformIO push and pull request coverage."

from contextlib import redirect_stdout
import io
import json
import re
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "tools"))
import ci_pr_run as ci


class WorkflowInventoryTest(unittest.TestCase):
    def test_all_jobs_use_the_same_push_coverage_gate(self):
        workflow = (Path(__file__).resolve().parents[2] / ".github/workflows/platformio.yml").read_text()
        parts = re.split(r"^  ([\w-]+):$", workflow.split("\njobs:\n", 1)[1], flags=re.MULTILINE)
        jobs = dict(zip(parts[1::2], parts[2::2]))
        self.assertTrue({"push-coverage", "build", "firmware-profiles", "offline-tools"} <= jobs.keys())
        for name, job in jobs.items():
            if name == "push-coverage":
                continue
            with self.subTest(name=name):
                self.assertIn("    needs: push-coverage\n", job)
                self.assertIn('    if: "!cancelled() && !needs.push-coverage.outputs.pr_run"\n', job)

    def test_controller_python_suites_have_ci_coverage(self):
        directory = Path(__file__).resolve().parent
        workflow = (directory.parents[1] / ".github/workflows/platformio.yml").read_text()
        scheduled = set(re.findall(r"^\s*(?:run: |runuser -u nobody -- )?python3? tests/controller/(\w+_test\.py)\b",
                                   workflow, re.MULTILINE))
        # HA discovery runs against live output from the native application harness.
        if "python tests/controller/run_tests.py --check-ha-discovery" in workflow:
            scheduled.add("ha_discovery_test.py")
        self.assertEqual({path.name for path in directory.glob("*_test.py")}, scheduled)


class PushCoverageTest(unittest.TestCase):
    def setUp(self):
        self.enterContext(redirect_stdout(io.StringIO()))
        self.head = {"repo": {"id": 42}, "ref": "topic", "sha": "a" * 40}
        self.base = {"repo": {"id": 42}, "sha": "b" * 40}
        self.run_data = {
            "event": "pull_request", "id": 123, "status": "in_progress",
            "head_repository": {"id": 42}, "head_branch": "topic", "head_sha": "a" * 40,
            "pull_requests": [{"head": self.head, "base": self.base}],
        }
        directory = tempfile.TemporaryDirectory()
        self.addCleanup(directory.cleanup)
        self.output = Path(directory.name) / "output"
        self.summary = Path(directory.name) / "summary"
        self.enterContext(patch.dict(ci.os.environ, {
            "GITHUB_REPOSITORY_ID": "42", "GITHUB_REPOSITORY": "owner/repo",
            "GITHUB_REF_NAME": "topic", "GITHUB_SHA": "a" * 40,
            "GITHUB_API_URL": "https://api.example.invalid", "GH_TOKEN": "test",
            "GITHUB_SERVER_URL": "https://example.invalid",
            "GITHUB_OUTPUT": str(self.output), "GITHUB_STEP_SUMMARY": str(self.summary),
        }))
        self.git = self.enterContext(patch.object(ci.subprocess, "run"))
        self.git.return_value.returncode = 0
        self.api = self.enterContext(patch.object(ci, "urlopen"))
        self.enterContext(patch.object(ci.time, "sleep"))

    @staticmethod
    def response(*runs):
        return io.BytesIO(json.dumps({"workflow_runs": runs}).encode())

    def test_same_repo_branch_and_tree_after_delayed_pr_event(self):
        self.api.side_effect = [self.response(), self.response(self.run_data)]
        ci.main()
        self.git.assert_called_once_with(
            ["git", "merge-base", "--is-ancestor", "b" * 40, "a" * 40], timeout=5)
        self.assertEqual(self.output.read_text().strip(), "pr_run=123")
        self.assertIn("https://example.invalid/owner/repo/actions/runs/123", self.summary.read_text())

    def test_inactive_or_unrelated_run_does_not_cover_push(self):
        changes = [
            {"event": "push"}, {"head_repository": {"id": 1}}, {"head_branch": "other"},
            {"head_sha": "c" * 40}, {"pull_requests": []},
            *({"status": status} for status in ("queued", "waiting", "completed")),
        ]
        for change in changes:
            with self.subTest(change=change):
                self.assertFalse(ci.covers_push(self.run_data | change, 42, "topic", "a" * 40))
        for target, key, value in [(self.head, "repo", {"id": 1}), (self.head, "ref", "other"),
                                   (self.head, "sha", "c" * 40), (self.base, "sha", "invalid")]:
            with self.subTest(key=key), patch.dict(target, {key: value}):
                self.assertFalse(ci.covers_push(self.run_data, 42, "topic", "a" * 40))
        self.git.assert_not_called()

    def test_diverged_base_or_unknown_ancestry_keeps_both_runs(self):
        for result in (1, 128):
            self.git.return_value.returncode = result
            self.assertFalse(ci.covers_push(self.run_data, 42, "topic", "a" * 40))

    def test_errors_and_no_active_pr_keep_push_checks(self):
        for response in [TimeoutError(), io.BytesIO(b"invalid"), self.response({})]:
            self.api.side_effect = [response]
            ci.main()
        self.api.side_effect = [self.response() for _ in range(3)]
        ci.main()
        self.api.side_effect = [self.response(self.run_data)]
        self.git.side_effect = subprocess.TimeoutExpired("git", 5)
        ci.main()
        self.assertFalse(self.output.exists())
        self.assertFalse(self.summary.exists())


if __name__ == "__main__":
    unittest.main()
