"""Exercise the local journal through the same CLI used by the operator."""

import hashlib
import json
from concurrent.futures import ThreadPoolExecutor
from contextlib import closing
from pathlib import Path
import sqlite3
import subprocess
import sys
import tempfile
import unittest


TOOL = Path(__file__).resolve().parents[2] / "tools" / "cycle_journal.py"


class CycleJournalTest(unittest.TestCase):
    def setUp(self):
        directory = tempfile.TemporaryDirectory()
        self.addCleanup(directory.cleanup)
        self.path = Path(directory.name) / "journal.sqlite"

    def cli(self, command, *args, success=True):
        result = subprocess.run([sys.executable, str(TOOL), command, str(self.path), *args],
                                capture_output=True, text=True, timeout=10)
        self.assertEqual(result.returncode, 0 if success else 1, result.stderr)
        if not success:
            self.assertNotIn("Traceback", result.stderr)
        return result.stdout

    def test_phase_clock_pause_accounting_restart_and_private_export(self):
        self.cli("start", "--title", "cycle", "--epoch", "100", "--phase", "Private phase", "60",
                 "--phase", "Observation", "30", "--phase", "Review", "0")
        def change(action, epoch, revision, ok=True):
            return self.cli("phase", action, "--epoch", str(epoch), "--expected-revision", str(revision), success=ok)
        def state(epoch):
            return json.loads(self.cli("phase-status", "--epoch", str(epoch)))
        self.assertEqual((state(110)["position"], state(110)["active_s"]), (1, 10))
        change("next", 150, 0, False)
        first = change("pause", 130, 0)
        self.assertEqual(change("pause", 130, 0), first)
        change("resume", 120, 1, False)
        self.assertEqual(state(100000)["active_s"], 30)
        change("next", 100000, 1, False)
        change("resume", 1000, 1)
        change("next", 1029, 2, False)
        change("next", 1030, 2)
        self.assertEqual(state(40000)["position"], 2)
        self.assertEqual(state(1040)["active_s"], 10)
        change("next", 1060, 3)
        self.assertEqual(change("pause", 130, 0), first)
        self.cli("finish", "--epoch", "1059", success=False)
        change("next", 1060, 4, False)
        self.cli("finish", "--epoch", "1070")
        change("pause", 1070, 4, False)
        self.assertEqual(state(90000)["active_s"], 10)
        private = json.loads(self.cli("summary"))
        self.assertEqual(private["phase_state"], state(1070))
        self.assertEqual(len(private["phase_changes"]), 5)
        self.assertEqual(len(private["phase_plan"]), 3)
        self.assertNotIn("phase", self.cli("summary", "--share"))

    def test_concurrent_phase_requests_and_rollback(self):
        self.cli("start", "--title", "cycle", "--epoch", "0", "--phase", "First", "0", "--phase", "Last", "0")
        def advance(action):
            return subprocess.run([sys.executable, str(TOOL), "phase", str(self.path), action, "--epoch", "1",
                                   "--expected-revision", "0"], capture_output=True).returncode
        with ThreadPoolExecutor(max_workers=2) as pool:
            self.assertEqual(sorted(pool.map(advance, ["next", "pause"])), [0, 1])
        saved = self.cli("summary")
        current = json.loads(saved)["phase_state"]
        action = "resume" if current["state"] == "paused" else "pause"
        with closing(sqlite3.connect(self.path)) as db:
            db.execute("CREATE TRIGGER fail BEFORE INSERT ON phase_changes BEGIN SELECT RAISE(ABORT,'fixture'); END")
        self.cli("phase", action, "--epoch", "2", "--expected-revision", "1", success=False)
        self.assertEqual(self.cli("summary"), saved)

    def test_inconsistent_phase_history_blocks_status_receipts_and_writes(self):
        self.cli("start", "--title", "Private", "--epoch", "100", "--phase", "A", "5", "--phase", "B", "0")
        self.cli("phase", "pause", "--epoch", "105", "--expected-revision", "0")
        self.cli("phase", "resume", "--epoch", "125", "--expected-revision", "1")
        original = self.path.read_bytes()
        shared = self.cli("summary", "--share")
        for sql in ("DELETE FROM phase_changes", "DELETE FROM phase_changes WHERE revision=1",
                    "UPDATE phase_changes SET active_s=300 WHERE revision=1",
                    "UPDATE phase_changes SET position=4 WHERE revision=2",
                    "UPDATE phase_changes SET epoch=104 WHERE revision=2",
                    "UPDATE phases SET position=4 WHERE position=2", "DROP TABLE phases",
                    "CREATE TABLE phase_profile(id TEXT,version TEXT,sha256 TEXT)"):
            with self.subTest(sql=sql):
                self.path.write_bytes(original)
                with closing(sqlite3.connect(self.path)) as db, db:
                    db.execute(sql)
                damaged = self.path.read_bytes()
                for args in (("phase-status", "--epoch", "140"), ("summary",),
                             ("phase", "resume", "--epoch", "125", "--expected-revision", "1"),
                             ("phase", "next", "--epoch", "140", "--expected-revision", "2"),
                             ("finish", "--epoch", "140")):
                    self.assertEqual(self.cli(*args, success=False), "")
                self.assertEqual(self.cli("summary", "--share"), shared)
                self.assertEqual(self.path.read_bytes(), damaged)

    def test_closed_phase_accepts_an_exact_retry_but_checks_the_clock(self):
        self.cli("start", "--title", "test", "--epoch", "10", "--phase", "A", "0")
        retry = ("phase", "pause", "--epoch", "15", "--expected-revision", "0")
        receipt = self.cli(*retry)
        self.cli("finish", "--epoch", "20")
        self.assertEqual(self.cli(*retry), receipt)
        with closing(sqlite3.connect(self.path)) as db, db:
            db.execute("UPDATE cycle SET end=12")
        self.cli(*retry, success=False)
        self.cli("phase-status", "--epoch", "20", success=False)
        self.cli("summary", success=False)

    def test_finish_checks_all_observation_times_before_closing(self):
        self.cli("start", "--title", "test", "--epoch", "10")
        for epoch in ("11", "12", "13"):
            self.cli("observe", "opening", "--epoch", epoch)
        with closing(sqlite3.connect(self.path)) as db:
            for value in (9, 12.5, "invalid"):
                with db:
                    db.execute("UPDATE observations SET epoch=? WHERE id=2", (value,))
                self.cli("finish", "--epoch", "14", success=False)
                self.assertIsNone(db.execute("SELECT end FROM cycle").fetchone()[0])

    def test_phase_readiness_follows_the_active_clock_and_requires_explicit_next(self):
        self.cli("start", "--title", "trial", "--epoch", "100", "--phase", "Observe", "60",
                 "--phase", "Review", "0")
        shared = self.cli("summary", "--share")

        def check(epoch, revision, remaining, earliest, ready, successor="Review"):
            status = json.loads(self.cli("phase-status", "--epoch", str(epoch)))
            self.assertEqual(status["revision"], revision)
            self.assertEqual(status["remaining_active_s"], remaining)
            self.assertEqual(status["next_name"], successor)
            self.assertEqual(status["earliest_next_epoch_s"], earliest)
            self.assertIs(status["can_advance"], ready)

        check(100, 0, 60, 160, False)
        check(160, 0, 0, 160, True)
        check(250, 0, 0, 250, True)
        self.cli("phase", "pause", "--epoch", "130", "--expected-revision", "0")
        check(999, 1, 30, None, False)
        self.cli("phase", "resume", "--epoch", "1000", "--expected-revision", "1")
        check(1029, 2, 1, 1030, False)
        self.cli("phase", "next", "--epoch", "1029", "--expected-revision", "2", success=False)
        check(1030, 2, 0, 1030, True)
        self.cli("phase", "next", "--epoch", "1030", "--expected-revision", "1", success=False)
        self.cli("phase", "next", "--epoch", "1030", "--expected-revision", "2")
        check(1030, 3, 0, None, False, None)
        self.assertEqual(self.cli("summary", "--share"), shared)

    def test_paused_or_closed_phase_cannot_advance_even_after_minimum(self):
        self.cli("start", "--title", "trial", "--epoch", "100", "--phase", "Observe", "0",
                 "--phase", "Review", "0")
        self.cli("phase", "pause", "--epoch", "100", "--expected-revision", "0")
        paused = json.loads(self.cli("phase-status", "--epoch", "150"))
        self.cli("phase", "next", "--epoch", "150", "--expected-revision", "1", success=False)
        self.cli("phase", "resume", "--epoch", "150", "--expected-revision", "1")
        self.cli("finish", "--epoch", "160")
        closed = json.loads(self.cli("phase-status", "--epoch", "200"))
        self.assertEqual(closed["as_of_epoch_s"], 160)
        self.assertEqual(closed["active_s"], 10)
        for state in (paused, closed):
            self.assertEqual(state["remaining_active_s"], 0)
            self.assertFalse(state["can_advance"])
            self.assertIsNone(state["earliest_next_epoch_s"])
        self.assertEqual(json.loads(self.cli("summary"))["phase_state"], closed)

    def test_phase_projection_cannot_offer_an_unrecordable_epoch(self):
        last = 2**63 - 1
        self.cli("start", "--title", "trial", "--epoch", str(last - 5), "--phase", "Observe", "5",
                 "--phase", "Review", "1", "--phase", "Finish", "0")
        status = json.loads(self.cli("phase-status", "--epoch", str(last - 1)))
        self.assertEqual(status["earliest_next_epoch_s"], last)
        self.cli("phase", "next", "--epoch", str(last), "--expected-revision", "0")
        status = json.loads(self.cli("phase-status", "--epoch", str(last)))
        self.assertEqual(status["remaining_active_s"], 1)
        self.assertIsNone(status["earliest_next_epoch_s"])
        self.assertFalse(status["can_advance"])

    def test_portable_phase_plan_is_pinned_before_cycle_creation(self):
        profile = json.loads((TOOL.parents[1] / "profiles/examples/storage-monitoring.json").read_text(encoding="utf-8"))
        profile.update(schema_version=2, phases=[{"id": "observe", "minimum_active_s": 10},
                                                 {"id": "review", "minimum_active_s": 0}])
        source = self.path.with_suffix(".json")
        source.write_text(json.dumps({**profile, "phases": [profile["phases"][0]]*2}), encoding="utf-8")
        self.cli("start", "--title", "test", "--epoch", "10", "--phase-profile", str(source), success=False)
        self.assertFalse(self.path.exists())
        source.write_text(json.dumps(profile), encoding="utf-8")
        digest = hashlib.sha256(source.read_bytes()).hexdigest()
        self.cli("start", "--title", "test", "--epoch", "10", "--phase-profile", str(source))
        source.unlink()
        self.cli("phase", "next", "--epoch", "20", "--expected-revision", "0")
        result = json.loads(self.cli("summary"))
        self.assertEqual(result["phase_profile"], dict(id=profile["id"], version=profile["version"], sha256=digest))
        self.assertEqual(result["phase_state"]["name"], "review")
        self.assertNotIn(digest, self.cli("summary", "--share"))

    def test_invalid_plan_and_legacy_cycle(self):
        for options in (("--phase", "same", "0", "--phase", "same", "60"), ("--phase", "phase", "-1"),
                        ("--phase", "phase", "invalid")):
            self.cli("start", "--title", "cycle", "--epoch", "0", *options, success=False)
            self.assertFalse(self.path.exists())
        self.cli("start", "--title", "cycle", "--epoch", "0")
        self.cli("phase-status", "--epoch", "0", success=False)
        self.assertNotIn("phase", self.cli("summary"))

    def test_private_observations_and_shareable_summary(self):
        self.cli("start", "--title", "Private pilot", "--epoch", "100")
        self.cli("observe", "watering", "--epoch", "160", "--attachment", "/local/private/photo.jpg")
        self.cli("observe", "opening", "--epoch", "130", "--note", "Private operator note")
        self.cli("observe", "note", "--epoch", "160", "--note", "Second observation")
        share = json.loads(self.cli("summary", "--share"))
        self.assertEqual(share, {"schema": 1, "state": "open", "duration_s": None,
                                 "counts": {"opening": 1, "watering": 1, "note": 1}})
        self.cli("finish", "--epoch", "159", success=False)
        self.cli("finish", "--epoch", "160")
        private = self.cli("summary")
        rows = json.loads(private)["observations"]
        self.assertEqual([row["kind"] for row in rows], ["opening", "watering", "note"])
        self.assertEqual(rows[1]["attachment"], "/local/private/photo.jpg")
        self.assertEqual(rows[0]["note"], "Private operator note")
        self.cli("observe", "opening", "--epoch", "130", success=False)
        self.cli("finish", "--epoch", "160", success=False)
        self.assertEqual(private, self.cli("summary"))
        self.assertEqual(json.loads(self.cli("summary", "--share")), {**share, "state": "closed", "duration_s": 60})

    def test_review_share_compares_exact_file_and_never_echoes_private_text(self):
        self.cli("start", "--title", "Private pilot", "--epoch", "100")
        self.cli("observe", "note", "--epoch", "110", "--note", "private details",
                 "--attachment", "private.jpg", "--event-id", "private-1")
        candidate = self.path.with_suffix(".json")
        old = self.cli("summary", "--share").strip()
        for newline in ("", "\n", "\r\n"):
            data = (old + newline).encode("ascii")
            candidate.write_bytes(data)
            report = json.loads(self.cli("review-share", candidate))
            self.assertEqual(report, dict(sha256=hashlib.sha256(data).hexdigest(), summary=json.loads(old)))
            self.assertEqual(candidate.read_bytes(), data)
        self.cli("finish", "--epoch", "150")
        final = self.cli("summary", "--share").strip()
        for bad in (old, self.cli("summary"), final + " private", final + "\n" + final,
                    final.replace('"note": 1', '"note": true'), final.replace('"note": 1', '"note": 0, "note": 1'),
                    final.replace('"duration_s": 50', '"duration_s": 51'), "private" * 10000):
            candidate.write_text(bad, encoding="ascii")
            result = subprocess.run([sys.executable, TOOL, "review-share", self.path, candidate],
                                    capture_output=True, text=True, timeout=10)
            self.assertEqual((result.returncode, result.stdout), (1, ""))
            self.assertNotIn("private", result.stderr.lower())
        candidate.write_text(final, encoding="ascii")
        self.assertEqual(json.loads(self.cli("review-share", candidate))["summary"]["duration_s"], 50)

    def test_inconsistent_cycle_times_never_generate_an_export(self):
        self.cli("start", "--title", "Private", "--epoch", "100")
        self.cli("observe", "opening", "--epoch", "120", "--note", "private")
        self.cli("finish", "--epoch", "140")
        original = self.path.read_bytes()
        for sql in ("UPDATE cycle SET start=-1", "UPDATE cycle SET end=99",
                    "UPDATE cycle SET end=141.5", "UPDATE observations SET epoch=99",
                    "UPDATE observations SET epoch=141", "UPDATE observations SET epoch=120.5",
                    "DELETE FROM cycle"):
            with self.subTest(sql=sql):
                self.path.write_bytes(original)
                with closing(sqlite3.connect(self.path)) as db, db:
                    db.execute(sql)
                for options in ((), ("--share",)):
                    self.assertEqual(self.cli("summary", *options, success=False), "")

    def test_shared_summary_is_independent_of_private_fields(self):
        shared = []
        for n in (0, 1):
            self.path = self.path.with_name(f"private-{n}.sqlite")
            self.cli("start", "--title", f"Title {n}", "--epoch", str(n),
                     "--cube-id", f"grova-core-00112233445{n}", "--phase", f"Phase {n}", "0")
            self.cli("observe", "opening", "--epoch", str(n), "--note", f"Secret {n}",
                     "--event-id", f"local-{n}", "--attachment", f"photo-{n}.jpg")
            self.cli("observe", "watering", "--epoch", str(n + 10))
            self.cli("finish", "--epoch", str(n + 10))
            shared.append(self.cli("summary", "--share"))
        self.assertEqual(shared[0], shared[1])
        self.assertEqual(json.loads(shared[0]), {"schema": 1, "state": "closed", "duration_s": 10,
                                                "counts": {"opening": 1, "watering": 1, "note": 0}})

    def test_unknown_stored_kind_cannot_enter_shared_counts(self):
        self.cli("start", "--title", "Imported cycle", "--epoch", "0")
        with closing(sqlite3.connect(self.path)) as db, db:
            db.execute("INSERT INTO observations(epoch,kind,note) VALUES(0,?,?)", ("private label", "note"))
        self.assertEqual(self.cli("summary", "--share", success=False), "")

    def test_keyed_observation_retries_are_atomic_and_private(self):
        self.cli("start", "--title", "cycle", "--epoch", "100")
        args = ["watering", "--epoch", "160", "--event-id", "private-42", "--note", "north bed"]
        with ThreadPoolExecutor(max_workers=2) as pool:
            list(pool.map(lambda _: self.cli("observe", *args), range(2)))
        self.cli("observe", *args, "--attachment", "other.jpg", success=False)
        self.cli("observe", "watering", "--epoch", "160", "--note", "north bed")
        self.cli("finish", "--epoch", "170")
        self.cli("observe", *args)
        self.cli("observe", "watering", "--epoch", "160", "--event-id", "new", success=False)
        self.assertEqual(len(json.loads(self.cli("summary"))["observations"]), 2)
        shared = self.cli("summary", "--share")
        self.assertEqual(json.loads(shared)["counts"]["watering"], 2)
        self.assertNotIn("private-42", shared)

    def test_compare_completed_journals_without_an_archive_or_private_metadata(self):
        baseline = self.path
        self.cli("start", "--title", "Private baseline", "--epoch", "100")
        self.cli("observe", "watering", "--epoch", "101")
        self.cli("finish", "--epoch", "130")
        self.path = baseline.with_name("second.sqlite")
        self.cli("start", "--title", "Private recent", "--epoch", "500")
        self.cli("compare", baseline, success=False)
        self.cli("observe", "note", "--epoch", "505", "--note", "Private message")
        self.cli("finish", "--epoch", "510")
        recent, self.path = self.path, baseline
        text = self.cli("compare", recent)
        self.assertNotIn("Private", text)
        first, second = json.loads(text)["cycles"]
        self.assertEqual(first["duration_s"], 30)
        self.assertEqual(second["difference_from_first"], {
            "duration_s": -20, "counts": {"opening": 0, "watering": -1, "note": 1}})

    def test_restore_keeps_private_data_phase_clock_and_retry_ids(self):
        source = self.path
        backup = source.with_name("copy.sqlite")
        restored = source.with_name("restored.sqlite")
        self.cli("start", "--title", "Private", "--epoch", "1", "--phase", "A", "1", "--phase", "B", "2")
        args = ("watering", "--epoch", "5", "--event-id", "retry", "--attachment", "private.png")
        self.cli("observe", *args)
        for i, action in enumerate(("pause", "resume", "next")):
            self.cli("phase", action, "--expected-revision", str(i), "--epoch", str(i + 2))
        before = self.cli("summary")
        with closing(sqlite3.connect(source)) as db:
            db.execute("PRAGMA journal_mode=WAL")
            db.execute("UPDATE cycle SET title='Committed'")
            db.commit()
            db.execute("UPDATE cycle SET title='Uncommitted'")
            report = self.cli("backup", backup)
            self.assertEqual(json.loads(report), {"observations": 1, "state": "open", "phases_started": 2})
            db.rollback()
        self.path = backup
        with closing(sqlite3.connect(backup)) as db:
            self.assertEqual(db.execute("PRAGMA journal_mode").fetchone()[0], "delete")
        self.assertEqual(report, self.cli("restore", restored))
        self.path = restored
        self.cli("observe", *args)
        self.assertEqual(self.cli("summary"), before.replace("Private", "Committed"))
        self.cli("finish", "--epoch", "6")
        self.assertEqual(json.loads(self.cli("backup", source.with_suffix(".final")))["state"], "closed")
        self.path = source
        self.assertEqual(json.loads(self.cli("summary"))["state"], "open")

    def test_copy_refuses_unrelated_or_inconsistent_journal_and_never_replaces_files(self):
        saved = self.path.with_name("saved.sqlite")
        self.cli("restore", saved, success=False)
        self.assertFalse(self.path.exists())
        self.cli("start", "--title", "Private", "--epoch", "7", "--phase", "A", "2")
        self.cli("observe", "opening", "--epoch", "8", "--event-id", "id")
        self.cli("finish", "--epoch", "9")
        original = self.path.read_bytes()
        for dest in (self.path, Path(str(self.path) + "-wal")):
            self.cli("backup", dest, success=False)
        for path in (saved, Path(str(saved) + "-journal")):
            path.write_bytes(b"keep")
            self.cli("restore", saved, success=False)
            self.assertEqual(path.read_bytes(), b"keep")
            path.unlink()
        self.assertEqual(self.path.read_bytes(), original)
        for sql in ("UPDATE phase_changes SET paused=1", "UPDATE observations SET epoch=10",
                    "UPDATE observation_ids SET observation_id=4", "DELETE FROM cycle",
                    "PRAGMA application_id=0", "DELETE FROM phase_changes"):
            with self.subTest(sql=sql):
                self.path.write_bytes(original)
                with closing(sqlite3.connect(self.path)) as db, db:
                    db.execute(sql)
                self.cli("restore", saved, success=False)
                self.assertFalse(saved.exists())

    def test_missing_foreign_existing_and_empty_cycles(self):
        self.cli("summary", success=False)
        self.cli("start", "--title", "bad", "--epoch", str(2**63), success=False)
        self.assertFalse(self.path.exists())
        self.path.write_bytes(b"existing file")
        self.cli("start", "--title", "cycle", "--epoch", "0", success=False)
        self.cli("observe", "opening", "--epoch", "0", success=False)
        self.assertEqual(self.path.read_bytes(), b"existing file")
        self.path.unlink()
        self.cli("start", "--title", "cycle", "--epoch", "100")
        self.cli("observe", "opening", "--epoch", "99", success=False)
        self.cli("observe", "note", "--epoch", "100", success=False)
        self.cli("start", "--title", "different", "--epoch", "0", success=False)
        self.cli("finish", "--epoch", "100")
        result = json.loads(self.cli("summary"))
        self.assertEqual(result["title"], "cycle")
        self.assertEqual(result["duration_s"], 0)
        self.assertEqual(result["observations"], [])


if __name__ == "__main__":
    unittest.main()
