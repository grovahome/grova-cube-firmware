"""Exercise the real read-only poll and HTTP delivery path on loopback."""

from contextlib import closing
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
import json
from pathlib import Path
import sqlite3
import sys
import tempfile
import threading
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "tools"))
from founder_event_webhook import endpoint, poll

CUBE = "grova-core-001122334455"
BOOT = "01" * 8


def status(kinds, boot=BOOT):
    warnings = {"INPUT_LOST", "NORMAL_CONFLICT", "FALLBACK_ACTIVE"}
    events = [dict(type=kind, sequence=i, severity="warning" if kind in warnings else "info",
                   device="dev1", name="private operator label") for i, kind in enumerate(kinds, 1)]
    return dict(cube_id=CUBE, hardware_profile="grova_founder_s3", boot_session_id=boot,
                event_log=dict(total=len(events), count=min(64, len(events)), events=events[:-65:-1]))


class GatewayTest(unittest.TestCase):
    def setUp(self):
        self.now = 1000
        self.state = status(["INPUT_LOST"])
        self.posts = []
        self.code = 204
        self.outage = None
        case = self

        class Handler(BaseHTTPRequestHandler):
            def log_message(self, *args):
                pass

            def do_GET(self):
                if self.path != "/api/v1/status":
                    self.send_error(404)
                    return
                if case.outage == "unavailable":
                    return self.send_error(503)
                body = json.dumps(case.state).encode()
                self.send_response(200)
                self.send_header("Content-Length", str(len(body)))
                self.end_headers()
                self.wfile.write(body[:len(body) // 2] if case.outage == "truncated" else body)

            def do_POST(self):
                if self.path != "/notify":
                    self.send_error(404)
                    return
                case.posts.append((self.headers["Idempotency-Key"], self.rfile.read(int(self.headers["Content-Length"]))))
                self.send_response(case.code)
                self.end_headers()

        server = ThreadingHTTPServer(("127.0.0.1", 0), Handler)
        thread = threading.Thread(target=server.serve_forever, daemon=True)
        thread.start()
        self.addCleanup(server.server_close)
        self.addCleanup(server.shutdown)
        self.origin = f"http://127.0.0.1:{server.server_port}"
        directory = tempfile.TemporaryDirectory()
        self.addCleanup(directory.cleanup)
        self.path = Path(directory.name) / "subscription.db"

    def tick(self, **filters):
        with closing(sqlite3.connect(self.path)) as db:
            return poll(db, self.origin, CUBE, self.origin + "/notify", lambda: self.now, **filters)

    def test_restart_replay_recovery_and_overwrite(self):
        self.assertEqual(self.tick(), "baseline")
        self.state = status(["INPUT_LOST", "RELEASED", "INPUT_LOST", "INPUT_RECOVERED"])
        self.assertEqual(self.tick(), "acknowledged")
        self.assertEqual(self.tick(), "cooldown")
        batch = json.loads(self.posts[0][1])
        self.assertEqual([event["sequence"] for event in batch["events"]], [3, 4])
        self.assertNotIn(b"private", self.posts[0][1])
        self.now += 60
        self.assertEqual(self.tick(), "no_events")
        self.state = status(["INPUT_LOST"] * 72)
        self.assertEqual(self.tick(), "acknowledged")
        batch = json.loads(self.posts[-1][1])
        self.assertEqual((batch["omitted_sequences"], len(batch["events"])), (4, 64))
        self.now += 60
        self.state = status(["INPUT_LOST"], "02" * 8)
        self.assertEqual(self.tick(), "acknowledged")
        self.now += 60
        self.state = status(["INPUT_LOST"] * 72)
        self.assertEqual(self.tick(), "no_events")

    def test_controller_outage_preserves_baseline_and_pending_delivery_across_restarts(self):
        self.outage = "unavailable"
        with self.assertRaisesRegex(ValueError, "HTTP 503"):
            self.tick()
        self.outage = None
        self.assertEqual(self.tick(), "baseline")
        self.state = status(["INPUT_LOST", "INPUT_RECOVERED"])
        self.outage = "truncated"
        with self.assertRaisesRegex(ValueError, "body_length"):
            self.tick()
        self.assertEqual(self.posts, [])
        self.outage = None
        self.code = 503
        self.assertEqual(self.tick(), "delivery_failed")
        self.assertEqual([e["sequence"] for e in json.loads(self.posts[0][1])["events"]], [2])

        # The receiver recovers while status is still unavailable.
        self.outage = "unavailable"
        self.code = 204
        self.now += 60
        self.assertEqual(self.tick(), "acknowledged")
        self.assertEqual(self.posts, [self.posts[0]] * 2)
        self.now += 60
        with self.assertRaisesRegex(ValueError, "HTTP 503"):
            self.tick()
        self.state = status(["INPUT_LOST", "INPUT_RECOVERED", "INPUT_LOST", "INPUT_RECOVERED"])
        self.outage = None
        self.assertEqual(self.tick(), "acknowledged")
        self.assertEqual([e["sequence"] for e in json.loads(self.posts[-1][1])["events"]], [3, 4])
        self.assertNotEqual(self.posts[0][0], self.posts[-1][0])
        self.now += 60
        self.assertEqual(self.tick(), "no_events")
        self.assertEqual(len(self.posts), 3)

    def test_ack_on_last_attempt_releases_the_next_batch_after_one_minute(self):
        self.assertEqual(self.tick(), "baseline")
        self.state = status(["INPUT_LOST", "FALLBACK_ACTIVE"])
        self.code = 503
        for delay in (60, 120, 240):
            self.assertEqual(self.tick(), "delivery_failed")
            self.now += delay - 1
            self.assertEqual(self.tick(), "cooldown")
            self.now += 1
        self.code = 204
        self.assertEqual(self.tick(), "acknowledged")
        self.assertEqual(self.posts, [self.posts[0]] * 4)
        self.state = status(["INPUT_LOST", "FALLBACK_ACTIVE", "FALLBACK_ENDED"])
        self.now += 59
        self.assertEqual(self.tick(), "cooldown")
        self.now += 1
        self.assertEqual(self.tick(), "acknowledged")
        self.assertEqual([e["sequence"] for e in json.loads(self.posts[-1][1])["events"]], [3])
        self.assertNotEqual(self.posts[0][0], self.posts[-1][0])

    def test_late_ack_does_not_shorten_a_newer_retry_reservation(self):
        self.assertEqual(self.tick(), "baseline")
        self.state = status(["INPUT_LOST", "INPUT_RECOVERED"])
        from founder_event_webhook import post
        def late_reply(url, body):
            self.now += 60
            with patch("founder_event_webhook.post", return_value=False):
                self.assertEqual(self.tick(), "delivery_failed")
            return post(url, body)

        with patch("founder_event_webhook.post", side_effect=late_reply):
            self.assertEqual(self.tick(), "acknowledged")
        self.now += 119
        self.assertEqual(self.tick(), "cooldown")
        self.now += 1
        self.assertEqual(self.tick(), "acknowledged")
        self.assertEqual(self.posts, [self.posts[0]] * 2)

    def test_failed_delivery_is_bounded_and_identical_after_restart(self):
        self.assertEqual(self.tick(), "baseline")
        self.state = status(["INPUT_LOST", "LIMIT_CLEARED"])
        self.code = 503
        for delay in (60, 120, 240, 480):
            self.assertEqual(self.tick(), "delivery_failed")
            self.assertEqual(self.tick(), "cooldown")
            self.now += delay
        self.assertEqual(self.tick(), "unacknowledged")
        self.assertEqual(self.tick(), "no_events")
        self.assertEqual(len(self.posts), 4)
        self.assertEqual(len(set(self.posts)), 1)
        self.state = status(["INPUT_LOST", "LIMIT_CLEARED", "INPUT_LOST"])
        self.code = 204
        self.assertEqual(self.tick(), "acknowledged")
        self.assertNotEqual(self.posts[-1][0], self.posts[0][0])

    def test_device_and_severity_subscription(self):
        rule = dict(device="dev1", warnings_only=True)
        self.assertEqual(self.tick(**rule), "baseline")
        self.state = status(["RELEASED", "INPUT_LOST", "INPUT_RECOVERED", "INPUT_LOST"])
        self.state["event_log"]["events"][0]["device"] = "dev2"
        self.assertEqual(self.tick(**rule), "acknowledged")
        self.assertEqual([e["sequence"] for e in json.loads(self.posts[0][1])["events"]], [2])
        with self.assertRaisesRegex(ValueError, "filter"):
            self.tick()

    def test_uncertain_delivery_and_concurrent_poll(self):
        self.assertEqual(self.tick(), "baseline")
        self.state = status(["INPUT_LOST", "INPUT_RECOVERED"])
        from founder_event_webhook import post
        def lose_reply(url, body):
            self.assertEqual(self.tick(), "cooldown")
            self.assertTrue(post(url, body))
            raise ConnectionResetError()
        with patch("founder_event_webhook.post", side_effect=lose_reply):
            self.assertEqual(self.tick(), "delivery_failed")
        self.now += 60
        self.assertEqual(self.tick(), "acknowledged")
        self.assertEqual(self.posts[0], self.posts[1])

    def test_exclusive_conflict_warning_and_recovery(self):
        self.assertEqual(self.tick(), "baseline")
        self.state = status(["RELEASED", "NORMAL_CONFLICT", "NORMAL_CONFLICT_ENDED"])
        self.assertEqual(self.tick(), "acknowledged")
        events = json.loads(self.posts[0][1])["events"]
        self.assertEqual([(e["type"], e["severity"]) for e in events],
                         [("NORMAL_CONFLICT", "warning"), ("NORMAL_CONFLICT_ENDED", "info")])

    def test_malformed_receiver_does_not_echo_private_url(self):
        for url in ("http://localhost:private", "http://private@localhost/webhook",
                    "http://localhost/webhook?private=two words", "http://[private"):
            with self.subTest(), self.assertRaises(ValueError) as error:
                endpoint(url)
            self.assertNotIn("private", str(error.exception))

    def test_foreign_database_preserved(self):
        with closing(sqlite3.connect(self.path)) as db:
            db.execute("CREATE TABLE existing (id INTEGER)")
        with self.assertRaisesRegex(ValueError, "state file"):
            self.tick()
        with closing(sqlite3.connect(self.path)) as db:
            self.assertEqual(db.execute("SELECT name FROM sqlite_master").fetchall(), [("existing",)])

    def test_only_typed_public_fields_can_leave_the_gateway(self):
        self.assertEqual(self.tick(), "baseline")
        self.state = status(["RELEASED", "INPUT_LOST"])
        event = self.state["event_log"]["events"][0]
        for field, value in (("priority", {"private": "note"}), ("priority", True), ("device", "private name"),
                             ("uptime_ms", -1), ("epoch_s", 2**32)):
            event[field] = value
            with self.assertRaises(ValueError):
                self.tick()
            event.pop(field)
        self.assertEqual(self.posts, [])
        event.update(type="private extension name", priority=6, uptime_ms=2**32-1, epoch_s=None)
        self.assertEqual(self.tick(), "acknowledged")
        self.assertEqual(json.loads(self.posts[0][1])["events"], [
            dict(type="UNKNOWN_EVENT", severity="warning", sequence=2, priority=6, uptime_ms=2**32-1, epoch_s=None)])
        self.assertNotIn(b"private", self.posts[0][1])

    def test_wrong_identity_and_broken_window_do_not_advance(self):
        self.assertEqual(self.tick(), "baseline")
        self.state = status(["INPUT_LOST", "FALLBACK_ENDED"])
        self.state["cube_id"] = CUBE + "1"
        with self.assertRaises(ValueError):
            self.tick()
        self.state["cube_id"] = CUBE
        self.state["event_log"]["events"][0]["sequence"] = 1
        with self.assertRaises(ValueError):
            self.tick()
        self.state = status(["INPUT_LOST", "FALLBACK_ENDED"])
        self.assertEqual(self.tick(), "acknowledged")
        self.assertEqual(len(self.posts), 1)


if __name__ == "__main__":
    unittest.main()
