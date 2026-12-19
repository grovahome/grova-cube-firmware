"""Exercise the gateway CLI during a receiver outage with the real cooldown clock."""

from contextlib import closing, ExitStack
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
import json
import os
from pathlib import Path
import sqlite3
import subprocess
import sys
import tempfile
import threading
import time

from event_webhook_test import CUBE, status

TOOL = Path(__file__).resolve().parents[2] / "tools/founder_event_webhook.py"


class Server(ThreadingHTTPServer):
    allow_reuse_address = True


def serve(stack, handler, port=0):
    server = Server(("127.0.0.1", port), handler)
    thread = threading.Thread(target=server.serve_forever, daemon=True)
    thread.start()
    stack.callback(thread.join)
    stack.callback(server.server_close)
    stack.callback(server.shutdown)
    return server.server_port


def exercise():
    events = ["RELEASED"]
    keys = []
    bodies = []

    class Handler(BaseHTTPRequestHandler):
        def log_message(self, *args):
            pass

    class Controller(Handler):
        def do_GET(self):
            if self.path != "/api/v1/status":
                return self.send_error(404)
            self.send_response(200)
            self.end_headers()
            self.wfile.write(json.dumps(status(events)).encode())

    class Receiver(Handler):
        def do_POST(self):
            if self.path != "/fixture":
                return self.send_error(404)
            keys.append(self.headers["Idempotency-Key"])
            bodies.append(json.loads(self.rfile.read(int(self.headers["Content-Length"]))))
            self.send_response(204)
            self.end_headers()

    with tempfile.TemporaryDirectory() as temporary, ExitStack() as servers:
        port = serve(servers, Controller)
        with ExitStack() as receiver:
            destination = serve(receiver, Receiver)
            state = Path(temporary) / "state.sqlite"
            def tick(expected, exit_code=0):
                proc = subprocess.run([sys.executable, str(TOOL), f"http://127.0.0.1:{port}", CUBE, str(state)],
                                      env={**os.environ, "GROVA_EVENT_WEBHOOK": f"http://127.0.0.1:{destination}/fixture"},
                                      capture_output=True, text=True, timeout=15)
                if proc.returncode != exit_code or proc.stdout.strip() != expected:
                    raise RuntimeError(f"Expected {expected}, got {proc.stdout.strip()} (exit {proc.returncode})")
            tick("baseline")
        events.append("INPUT_LOST")
        tick("delivery_failed", 1)
        events.append("INPUT_RECOVERED")
        with ExitStack() as restored:
            serve(restored, Receiver, destination)
            tick("cooldown")
            # Observe the gateway's committed deadline. Never shorten it in test state.
            def wait_due():
                with closing(sqlite3.connect(state.resolve().as_uri() + "?mode=ro", uri=True)) as db:
                    due, = db.execute("SELECT due FROM delivery").fetchone()
                while (delay := due - time.time()) > 0:
                    time.sleep(min(delay, 30))
            wait_due()
            tick("acknowledged")
            tick("cooldown")
            wait_due()
            tick("acknowledged")
            if [[e["type"] for e in body["events"]] for body in bodies] != [["INPUT_LOST"], ["INPUT_RECOVERED"]]:
                raise RuntimeError("Expected one warning and one subsequent recovery after the outage")
            if len(set(keys)) != 2 or None in keys:
                raise RuntimeError("Expected two distinct delivery keys")
    print("Gateway CLI passed: connection refusal, real cooldown across process restarts, warning and recovery delivery")


if __name__ == "__main__":
    exercise()
