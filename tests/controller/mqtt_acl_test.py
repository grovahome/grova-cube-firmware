"""Verify Founder topic permissions with disposable accounts on a loopback broker."""

from contextlib import closing, contextmanager, ExitStack
from pathlib import Path
from queue import Queue
import secrets
import socket
import subprocess
import sys
import tempfile
import time
import unittest

import paho.mqtt.client as mqtt

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "tools"))
from founder_mqtt_acl import render_acl


FIRST = "grova-core-001122334455"
SECOND = "grova-core-AABBCCDDEEFF"


class Peer:
    def __init__(self, user, password, port):
        self.messages, self.published, self.subscribed = Queue(), Queue(), Queue()
        connected = Queue()
        self.client = mqtt.Client(mqtt.CallbackAPIVersion.VERSION2, protocol=mqtt.MQTTv5)
        self.client.username_pw_set(user, password)
        self.client.on_connect = lambda c, u, flags, rc, props: connected.put(rc)
        self.client.on_publish = lambda c, u, mid, rc, props: self.published.put((mid, rc.value))
        self.client.on_subscribe = lambda c, u, mid, codes, props: self.subscribed.put((mid, codes))
        self.client.on_message = lambda c, u, msg: self.messages.put((msg.topic, msg.payload, msg.retain))
        self.client.connect("127.0.0.1", port)
        self.client.loop_start()
        try:
            if connected.get(timeout=5).is_failure:
                raise RuntimeError("Test broker refused a fixture account")
        except Exception:
            self.close()
            raise

    def subscribe(self, topic):
        rc, requested = self.client.subscribe(topic, qos=1)
        mid, codes = self.subscribed.get(timeout=5)
        if rc != mqtt.MQTT_ERR_SUCCESS or requested != mid or any(c.is_failure for c in codes):
            raise RuntimeError("Test subscription failed")

    def publish(self, topic, payload=b"fixture", retain=False):
        request = self.client.publish(topic, payload, qos=1, retain=retain)
        mid, reason = self.published.get(timeout=5)
        if mid != request.mid:
            raise RuntimeError("Unexpected publish acknowledgment")
        return reason

    def close(self):
        self.client.disconnect()
        self.client.loop_stop()


@contextmanager
def broker(directory, port):
    with (directory / "broker.log").open("ab") as log:
        process = subprocess.Popen(["mosquitto", "-c", "broker.conf"], cwd=directory,
                                   stdout=log, stderr=subprocess.STDOUT)
        try:
            deadline = time.monotonic() + 5
            while process.poll() is None and time.monotonic() < deadline:
                try:
                    with socket.create_connection(("127.0.0.1", port), timeout=0.1):
                        break
                except OSError:
                    time.sleep(0.05)
            else:
                raise RuntimeError((directory / "broker.log").read_text(errors="replace"))
            yield
        finally:
            process.terminate()
            process.wait(timeout=5)


class FounderAclTest(unittest.TestCase):
    def test_only_exact_distinct_founder_ids(self):
        for ids in ([], [FIRST, FIRST], ["grova-core-+"], [FIRST + "\n"], [SECOND.lower()]):
            with self.subTest(ids=ids), self.assertRaises(ValueError):
                render_acl(ids)

    def test_two_controllers_and_operator_and_observer_permissions(self):
        with tempfile.TemporaryDirectory() as temporary:
            directory = Path(temporary)
            with socket.socket() as reserved:
                reserved.bind(("127.0.0.1", 0))
                port = reserved.getsockname()[1]
            (directory / "acl").write_text(render_acl([FIRST, SECOND]), encoding="ascii")
            users = [FIRST, SECOND, "operator-" + FIRST, "observer-" + FIRST]
            password = secrets.token_hex(16)
            for index, name in enumerate(users):
                subprocess.run(["mosquitto_passwd", "-b", *(["-c"] if index == 0 else []),
                                "passwd", name, password], cwd=directory, check=True,
                               stdout=subprocess.DEVNULL)
            (directory / "broker.conf").write_text(
                f"listener {port} 127.0.0.1\nallow_anonymous false\npassword_file passwd\nacl_file acl\n"
                "persistence true\nautosave_interval 1\n",
                encoding="ascii")
            base = "grova/v1/cubes/" + FIRST + "/"
            other = "grova/v1/cubes/" + SECOND + "/"
            with broker(directory, port):
                with ExitStack() as clients:
                    def client(name):
                        peer = Peer(name, password, port)
                        clients.callback(peer.close)
                        return peer

                    cube, neighbour, operator, observer = map(client, users)
                    cube.subscribe(base + "command")
                    observer.subscribe("grova/v1/cubes/#")
                    self.assertEqual(operator.publish(base + "command", retain=True), 0)
                    self.assertEqual(cube.messages.get(timeout=5), (base + "command", b"fixture", False))
                    # A fresh subscription receives the saved packet with RETAIN set.
                    fresh = client(FIRST)
                    fresh.subscribe(base + "command")
                    self.assertEqual(fresh.messages.get(timeout=5), (base + "command", b"fixture", True))
                    for peer, topic in ((cube, base + "command"), (cube, other + "telemetry"),
                                        (operator, other + "command"), (operator, base + "ack"),
                                        (observer, base + "command"), (observer, base + "telemetry")):
                        self.assertEqual(peer.publish(topic), 0x87)  # MQTT 5 Not authorized
                    # Broker has acknowledged the other cube's publish before the visible sentinel.
                    self.assertLess(neighbour.publish(other + "telemetry"), 0x80)
                    for route in ("availability", "telemetry", "virtual-signals", "ack"):
                        self.assertEqual(cube.publish(base + route), 0)
                        self.assertEqual(observer.messages.get(timeout=5), (base + route, b"fixture", False))

                    database = directory / "mosquitto.db"
                    self.assertEqual(operator.publish(base + "command", b"before-restart", retain=True), 0)
                    saved_at = database.stat().st_mtime_ns if database.exists() else None
                    self.assertEqual(cube.publish(base + "availability", b"online", retain=True), 0)
                    deadline = time.monotonic() + 6
                    while not database.exists() or database.stat().st_mtime_ns == saved_at:
                        if time.monotonic() >= deadline:
                            self.fail("Broker did not save the retained fixture")
                        time.sleep(0.05)
            with broker(directory, port), closing(Peer(FIRST, password, port)) as recovered:
                recovered.subscribe(base + "command")
                self.assertEqual(recovered.messages.get(timeout=5), (base + "command", b"before-restart", True))


if __name__ == "__main__":
    unittest.main()
