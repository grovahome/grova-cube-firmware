"""Verify Founder topic permissions with disposable accounts on a loopback broker."""

from contextlib import closing, contextmanager, ExitStack
from pathlib import Path
from queue import Empty, Queue
import ssl
import json
import os
import secrets
import socket
import subprocess
import sys
import tempfile
import time
from types import SimpleNamespace
import unittest

import paho.mqtt.client as mqtt

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "tools"))
from founder_mqtt_acl import render_acl
from founder_ha_discovery import discovery_payload
from founder_share_input import Route
from founder_sensor_node import SensorNode
from founder_sensor_contract import SIGNALS


FIRST = "grova-core-001122334455"
SECOND = "grova-core-AABBCCDDEEFF"


class Peer:
    def __init__(self, user, password, port, *, founder_session=False):
        self.messages, self.published, self.subscribed = Queue(), Queue(), Queue()
        connected = Queue()
        if founder_session:
            self.client = mqtt.Client(mqtt.CallbackAPIVersion.VERSION2, client_id=user, clean_session=True,
                                      protocol=mqtt.MQTTv311, reconnect_on_failure=False)
            self.client.will_set(f"grova/v1/cubes/{user}/availability", "offline", qos=1, retain=True)
        else:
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

    def subscribe(self, topic, qos=1):
        rc, requested = self.client.subscribe(topic, qos=qos)
        mid, codes = self.subscribed.get(timeout=5)
        if rc != mqtt.MQTT_ERR_SUCCESS or requested != mid or any(c.is_failure for c in codes):
            raise RuntimeError("Test subscription failed")
        return [code.value for code in codes]

    def publish(self, topic, payload=b"fixture", retain=False, qos=1):
        request = self.client.publish(topic, payload, qos=qos, retain=retain)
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
            yield process
        finally:
            process.terminate()
            process.wait(timeout=5)


@contextmanager
def broker_fixture(inputs=(), shares=(), nodes=(), automation_shares=(), ha_virtual_signals=()):
    with tempfile.TemporaryDirectory() as temporary:
        directory = Path(temporary)
        with socket.socket() as reserved:
            reserved.bind(("127.0.0.1", 0))
            port = reserved.getsockname()[1]
        (directory / "acl").write_text(render_acl([FIRST, SECOND], home_assistant=True, inputs=inputs, shares=shares,
                                                  nodes=nodes, automation_shares=automation_shares,
                                                  ha_virtual_signals=ha_virtual_signals),
                                       encoding="ascii")
        users = [FIRST, SECOND, "operator-" + FIRST, "observer-" + FIRST]
        password = secrets.token_hex(16)
        senders = [f"input-{cube}-{sensor}" for cube, sensor in inputs]
        senders.extend(f"share-{cube}-{sensor}" for _, cube, sensor in [*shares, *automation_shares])
        senders.extend(SensorNode(*spec).user for spec in nodes)
        for index, name in enumerate([*users, *senders, "founder-discovery", "founder-homeassistant"]):
            subprocess.run(["mosquitto_passwd", "-b", *(["-c"] if index == 0 else []),
                            "passwd", name, password], cwd=directory, check=True,
                           stdout=subprocess.DEVNULL)
        (directory / "broker.conf").write_text(
            f"listener {port} 127.0.0.1\nallow_anonymous false\npassword_file passwd\nacl_file acl\n"
            "persistence true\nautosave_interval 1\n",
            encoding="ascii")
        yield directory, port, password, users


def tls_listener(directory):
    def openssl(*args):
        subprocess.run(["openssl", *args], cwd=directory, check=True, capture_output=True)
    openssl("req", "-x509", "-newkey", "rsa:2048", "-nodes", "-days", "2", "-subj", "/CN=fixture",
            "-keyout", "ca.key", "-out", "ca.pem", "-addext", "basicConstraints=critical,CA:TRUE",
            "-addext", "keyUsage=critical,keyCertSign,cRLSign")
    openssl("req", "-new", "-newkey", "rsa:2048", "-nodes", "-subj", "/CN=localhost",
            "-keyout", "broker.key", "-out", "broker.csr")
    (directory / "extensions").write_text("basicConstraints=CA:FALSE\nsubjectAltName=DNS:localhost\nextendedKeyUsage=serverAuth\n")
    openssl("x509", "-req", "-in", "broker.csr", "-CA", "ca.pem", "-CAkey", "ca.key",
            "-CAcreateserial", "-days", "1", "-extfile", "extensions", "-out", "broker.pem")
    with socket.socket() as reserved:
        reserved.bind(("127.0.0.1", 0))
        port = reserved.getsockname()[1]
    with (directory / "broker.conf").open("a") as stream:
        stream.write(f"listener {port} 127.0.0.1\ncertfile {directory}/broker.pem\nkeyfile {directory}/broker.key\n")
    return port


class FounderAclTest(unittest.TestCase):
    def test_automation_share_graph_and_authority(self):
        third = "grova-core-123456789ABC"
        cubes = [FIRST, SECOND, third]
        routes = [(FIRST, SECOND, "room"), (SECOND, third, "air"), (FIRST, third, "ambient")]
        self.assertEqual(render_acl(cubes, automation_shares=routes), render_acl(cubes, shares=routes))
        for source, target, sensor in [(third, FIRST, "feedback"), (SECOND, FIRST, "feedback")]:
            cmd = [sys.executable, str(Path(__file__).resolve().parents[2] / "tools/founder_mqtt_acl.py"), *cubes,
                   "--share", source, target, sensor]
            for route in routes:
                cmd.extend(["--automation-share", *route])
            result = subprocess.run(cmd, capture_output=True, text=True)
            self.assertNotEqual(result.returncode, 0)
            self.assertEqual(result.stdout, "")
            self.assertIn("Cycle", result.stderr)
        with self.assertRaises(ValueError):
            render_acl(cubes, automation_shares=[(FIRST, third, "ambient"), (SECOND, third, "ambient")])

    def test_node_cadence_quality_and_replacement(self):
        calls = []
        def publish(topic, payload, qos, retain):
            self.assertEqual((qos, retain), (0, False))
            calls.append(json.loads(payload))
            return SimpleNamespace(rc=mqtt.MQTT_ERR_SUCCESS)
        client = SimpleNamespace(publish=publish)
        suffixes = {"climate.temperature_c": "t", "climate.humidity_pct": "h", "climate.pressure_hpa": "p",
                    "climate.co2_ppm": "c", "light.lux": "l", "light.uv_index": "u", "distance.mm": "d"}
        self.assertEqual(SIGNALS.keys(), suffixes.keys())
        for signal, (unit, low, high) in SIGNALS.items():
            calls.clear()
            node = SensorNode(FIRST, "001122AA55FF", signal)
            self.assertEqual(node.descriptor["input_id"], "n001122aa55ff" + suffixes[signal])
            row = dict(v=1, node_id="001122AA55FF", signal=signal, unit=unit, quality="OK", epoch_s=100, value=low)
            def send(tick, now=100, **changes):
                node.send(client, json.dumps({**row, **changes}).encode(), now, tick)
            for changes in (dict(v=True), dict(node_id="001122AA55FE"), dict(unit="?"), dict(quality="STALE"),
                            dict(value=low - 1), dict(value=high + 1), dict(value=False), dict(epoch_s=101),
                            dict(epoch_s=91)):
                send(0, **changes)
            self.assertFalse(calls)
            send(0)
            send(1.99, 101, epoch_s=101)
            send(2, 102)  # Duplicate measurement.
            send(2, 102, epoch_s=102, value=high)
            self.assertEqual([p["value"] for p in calls], [low, high])
            replacement = SensorNode(FIRST, "001122AA55FE", signal)
            self.assertNotEqual(node.descriptor_topic, replacement.descriptor_topic)
            self.assertNotEqual(node.descriptor["topic"], replacement.descriptor["topic"])

    def test_node_input_units(self):
        for signal, raw_unit, low, sample, expected, high in [
                ("climate.temperature_c", "F", -112, 77, 25, 302),
                ("climate.pressure_hpa", "Pa", 10000, 101325, 1013.25, 130000),
                ("climate.pressure_hpa", "kPa", 10, 101.3, 1013, 130),
                ("distance.mm", "cm", 0, 35, 350, 10000),
                ("distance.mm", "m", 0, 0.875, 875, 100)]:
            with self.subTest(signal=signal, unit=raw_unit):
                spec = (FIRST, "001122AA55FF", signal)
                canonical = SensorNode(*spec)
                node = SensorNode(*spec, input_unit=raw_unit)
                self.assertEqual(node.descriptor, canonical.descriptor)
                self.assertEqual(node.user, canonical.user)
                calls = []

                def publish(topic, payload, qos, retain):
                    self.assertEqual((topic, qos, retain), (canonical.descriptor["topic"], 0, False))
                    calls.append(json.loads(payload))
                    return SimpleNamespace(rc=mqtt.MQTT_ERR_SUCCESS)

                client = SimpleNamespace(publish=publish)
                row = dict(v=1, node_id=spec[1], signal=signal, unit=raw_unit, quality="OK", epoch_s=100, value=sample)
                canonical.send(client, json.dumps(row).encode(), 100, 0)
                unit, minimum, maximum = SIGNALS[signal]
                for bad in [dict(unit=unit), dict(node_id="001122AA55FE"), dict(signal="light.lux"), dict(epoch_s=91),
                            dict(quality="STALE"), dict(value=low - 0.01), dict(value=high + 0.01), dict(value=True),
                            dict(value=float("nan")), dict(value=float("inf")), dict(value=10**340)]:
                    node.send(client, json.dumps({**row, **bad}).encode(), 100, 0)
                self.assertEqual(calls, [])
                for tick, raw in [(0, low), (2, sample), (4, high)]:
                    line = json.dumps({**row, "epoch_s": 100 + tick, "value": raw}).encode()
                    node.send(client, line, 100 + tick, tick)
                self.assertEqual(calls, [
                    dict(v=1, epoch_s=100, unit=unit, value=minimum),
                    dict(v=1, epoch_s=102, unit=unit, value=expected),
                    dict(v=1, epoch_s=104, unit=unit, value=maximum)])

    def test_node_unit_cli_rejects_mismatches_before_connecting(self):
        tool = Path(__file__).resolve().parents[2] / "tools/founder_sensor_node.py"
        for action, unit, error in [("describe", "cm", "only to run"), ("withdraw", "m", "only to run"),
                                    ("run", "Pa", "mm, cm, m"), ("run", "CM", "mm, cm, m")]:
            cmd = [sys.executable, "-S", str(tool), action, FIRST, "001122AA55FF", "distance.mm", "--input-unit", unit]
            result = subprocess.run(cmd, capture_output=True, text=True)
            self.assertNotEqual(result.returncode, 0)
            self.assertIn(error, result.stderr)

    def test_node_discovery_reading_and_withdrawal(self):
        spec = (FIRST, "001122AA55FF", "climate.humidity_pct")
        node = SensorNode(*spec)
        replacement_spec = (FIRST, "001122AA55FE", "climate.humidity_pct")
        replacement = SensorNode(*replacement_spec)
        desc = node.descriptor
        with self.assertRaises(ValueError):
            render_acl([FIRST], inputs=[(FIRST, desc["input_id"])], nodes=[spec])
        with broker_fixture(nodes=[spec, replacement_spec]) as (directory, port, password, _):
            secure = tls_listener(directory)
            with broker(directory, port), ExitStack() as stack:
                def peer(user):
                    return stack.enter_context(closing(Peer(user, password, port)))
                def cli(action, line=""):
                    path = Path(__file__).resolve().parents[2] / "tools/founder_sensor_node.py"
                    result = subprocess.run([sys.executable, str(path), action, *spec, "--host", "localhost",
                                             "--ca", str(directory / "ca.pem"), "--port", str(secure)],
                                            input=line, text=True, capture_output=True, timeout=15,
                                            env={**os.environ, "GROVA_NODE_PASSWORD": password})
                    self.assertEqual(result.returncode, 0, result.stderr)
                    return result.stdout
                receiver = peer(FIRST)
                receiver.subscribe(desc["topic"])
                stamp = int(time.time())
                row = dict(v=1, node_id=spec[1], signal=spec[2], unit="%", quality="OK", epoch_s=stamp, value=0)
                cli("run", json.dumps(row) + "\n")
                topic, raw, retained = receiver.messages.get(timeout=4)
                self.assertEqual((topic, retained), (desc["topic"], False))
                self.assertEqual(json.loads(raw), dict(v=1, epoch_s=stamp, value=0, unit="%"))
                observer = peer("observer-" + FIRST)
                observer.subscribe(f"grova/v1/cubes/{FIRST}/nodes/+/descriptor")
                topic, raw, retained = observer.messages.get(timeout=4)
                self.assertEqual((topic, retained), (node.descriptor_topic, True))
                self.assertEqual(json.loads(raw), json.loads(cli("describe")))
                sender = peer(node.user)
                self.assertEqual(sender.publish(f"grova/v1/cubes/{FIRST}/command"), 0x87)
                self.assertEqual(sender.publish(replacement.descriptor["topic"]), 0x87)
                self.assertEqual(peer(replacement.user).publish(desc["topic"]), 0x87)
                cli("withdraw")
                self.assertEqual(observer.messages.get(timeout=4)[1], b"")
                observer.subscribe(node.descriptor_topic)
                with self.assertRaises(Empty):
                    observer.messages.get(timeout=.3)

    def test_share_requires_fresh_physical_evidence(self):
        route = Route(FIRST, SECOND, "remote", "SHT4x@ch0/0x44", "climate.humidity_pct")
        calls = []
        def publish(topic, packet, **options):
            calls.append((topic, json.loads(packet), options))
            return SimpleNamespace(rc=mqtt.MQTT_ERR_SUCCESS)
        client = SimpleNamespace(publish=publish)
        row = dict(id=route.signal, source=route.sensor, quality="OK", valid=True, unit="%", age_ms=1, value=0)
        status = dict(cube_id=FIRST, time_synced=True, epoch_s=100, signals=[row])
        def receive(body, *, retain=False, topic=route.read_topic):
            route.forward(client, SimpleNamespace(topic=topic, payload=body, retain=retain), 100)
        for change in (dict(quality="STALE"), dict(age_ms=-1), dict(age_ms=True), dict(age_ms=8001),
                       dict(value=False), dict(value=101), dict(unit="C"), dict(valid=False)):
            receive(json.dumps({**status, "signals": [{**row, **change}]}).encode())
        wire = json.dumps(status).encode()
        receive(wire, retain=True)
        receive(wire, topic=route.write_topic)
        receive(json.dumps({**status, "signals": [row, row]}).encode())
        receive(wire.replace(b'"epoch_s": 100', b'"epoch_s": 99, "epoch_s": 100'))
        receive(wire + b" " * 32768)
        self.assertFalse(calls)
        receive(wire)
        receive(wire)
        self.assertEqual(calls, [(route.write_topic, dict(v=1, unit="%", epoch_s=99, value=0),
                                  dict(qos=0, retain=False))])

    def test_node_and_shared_distance_and_uv_match(self):
        cases = (("VL53L0X@ch0/0x29", "distance.mm", "mm", 100000, 421),
                 ("LTR390@ch1/0x53", "light.uv_index", "index", 100, 2.5))
        for sensor, signal, unit, maximum, value in cases:
            with self.subTest(signal=signal):
                desc = SensorNode(SECOND, "001122AA55FF", signal).descriptor
                self.assertEqual((desc["unit"], desc["minimum"], desc["maximum"]), (unit, 0, maximum))
                route = Route(FIRST, SECOND, desc["input_id"], sensor, signal)
                calls = []
                def publish(topic, packet, **options):
                    calls.append((topic, json.loads(packet)))
                    return SimpleNamespace(rc=mqtt.MQTT_ERR_SUCCESS)
                client = SimpleNamespace(publish=publish)
                row = dict(id=signal, source=sensor, unit=unit, quality="OK", valid=True, age_ms=1200, value=value)
                for change in (dict(source="mqtt/other"), dict(unit="lx"), dict(value=maximum + 1), {}):
                    data = dict(cube_id=FIRST, time_synced=True, epoch_s=100, signals=[dict(row, **change)])
                    message = SimpleNamespace(topic=route.read_topic, payload=json.dumps(data).encode(), retain=False)
                    route.forward(client, message, 100)
                    if change:
                        self.assertFalse(calls)
                self.assertEqual(calls, [(desc["topic"], dict(v=1, epoch_s=98, value=value, unit=unit))])

    def test_relay_applies_chip_range_only_to_the_selected_model(self):
        laser = "VL53L0X@ch6/0x29"
        with self.assertRaises(ValueError):
            Route(FIRST, SECOND, "remote", laser, "light.lux")
        for source, values in ((laser, (30, 2000)), ("Other@ch6/0x30", (0, 29, 30, 30.5, 2000, 2001, 100000))):
            calls = []
            def publish(topic, packet, **options):
                calls.append(json.loads(packet)["value"])
                return SimpleNamespace(rc=mqtt.MQTT_ERR_SUCCESS)
            route = Route(FIRST, SECOND, "remote", source, "distance.mm")
            for epoch, value in enumerate((0, 29, 30, 30.5, 2000, 2001, 100000, 100001), 100):
                row = dict(id="distance.mm", source=source, unit="mm", valid=True, quality="OK", age_ms=0, value=value)
                body = dict(cube_id=FIRST, time_synced=True, epoch_s=epoch, signals=[row])
                message = SimpleNamespace(topic=route.read_topic, retain=False, payload=json.dumps(body).encode())
                route.forward(SimpleNamespace(publish=publish), message, epoch)
            self.assertEqual(calls, list(values))

    def test_shared_physical_reading_over_tls(self):
        source = "SHT4x@ch0/0x44"
        signal = "climate.humidity_pct"
        route = Route(FIRST, SECOND, "remote", source, signal)
        for shares, inputs in (([(FIRST, FIRST, "remote")], []), ([(FIRST, SECOND, "remote")] * 2, []),
                               ([(FIRST, SECOND, "remote")], [(SECOND, "remote")])):
            with self.assertRaises(ValueError):
                render_acl([FIRST, SECOND], inputs=inputs, shares=shares)
        with broker_fixture(automation_shares=[(FIRST, SECOND, "remote")]) as (directory, port, password, _):
            tls_port = tls_listener(directory)
            relay = route.client(password, ssl.create_default_context(cafile=str(directory / "ca.pem")))
            ready = Queue()
            relay.on_subscribe = lambda c, u, mid, codes, props: ready.put(codes)
            relay.connect_async("localhost", tls_port)
            relay.loop_start()
            try:
                for iteration in range(2):
                    with broker(directory, port), ExitStack() as stack:
                        self.assertFalse(ready.get(timeout=12)[0].is_failure)
                        publisher = stack.enter_context(closing(Peer(FIRST, password, port)))
                        receiver = stack.enter_context(closing(Peer(SECOND, password, port)))
                        receiver.subscribe(route.write_topic)
                        epoch = int(time.time())
                        sample = dict(id=signal, source=source, quality="OK", valid=True,
                                      unit="%", age_ms=1200, value=40 + iteration)
                        status = dict(cube_id=FIRST, epoch_s=epoch, time_synced=True, signals=[sample])
                        for invalid in ({**status, "cube_id": SECOND}, {**status, "time_synced": False},
                                        {**status, "epoch_s": epoch - 15},
                                        {**status, "signals": [{**sample, "source": "mqtt/remote"}]}):
                            publisher.publish(route.read_topic, json.dumps(invalid))
                        publisher.publish(route.read_topic, json.dumps(status))
                        topic, packet, retained = receiver.messages.get(timeout=5)
                        self.assertEqual((topic, retained), (route.write_topic, False))
                        self.assertEqual(json.loads(packet), dict(v=1, unit="%", epoch_s=epoch-2, value=40+iteration))
                        publisher.publish(route.read_topic, json.dumps(status))
                        with self.assertRaises(Empty):
                            receiver.messages.get(timeout=0.3)
                        restricted = stack.enter_context(closing(Peer(route.user, password, port)))
                        for forbidden in (route.read_topic, f"grova/v1/cubes/{SECOND}/command",
                                          f"grova/v1/cubes/{SECOND}/input/other"):
                            self.assertEqual(restricted.publish(forbidden), 0x87)
            finally:
                relay.disconnect()
                relay.loop_stop()

    def test_isolated_sensor_publishers(self):
        for invalid in ([(SECOND, "room")], [(FIRST, "+")], [(FIRST, "room")] * 2,
                        [(FIRST, str(i)) for i in range(5)]):
            with self.assertRaises(ValueError):
                render_acl([FIRST], inputs=invalid)
        inputs = [(FIRST, "room"), (SECOND, "room")]
        with broker_fixture(inputs) as (directory, port, password, _), broker(directory, port), ExitStack() as stack:
            def peer(name):
                return stack.enter_context(closing(Peer(name, password, port)))
            cube, other = peer(FIRST), peer(SECOND)
            sender, second = (peer(f"input-{c}-room") for c in (FIRST, SECOND))
            a, b = (f"grova/v1/cubes/{c}/input/room" for c in (FIRST, SECOND))
            cube.subscribe("grova/v1/cubes/+/input/+")
            other.subscribe("grova/v1/cubes/+/input/+")
            self.assertEqual(sender.publish(a, b"first"), 0)
            self.assertEqual(second.publish(b, b"second"), 0)
            self.assertEqual(cube.messages.get(timeout=5), (a, b"first", False))
            self.assertEqual(other.messages.get(timeout=5), (b, b"second", False))
            for target in (b, a + "2", f"grova/v1/cubes/{FIRST}/command"):
                self.assertEqual(sender.publish(target), 0x87)
            self.assertEqual(cube.publish(a), 0x87)
            self.assertEqual(peer("operator-" + FIRST).publish(a), 0x87)

    def test_founder_will_and_clean_reconnect(self):
        base = f"grova/v1/cubes/{FIRST}/"
        availability, command = base + "availability", base + "command"
        with broker_fixture() as (directory, port, password, _), broker(directory, port), ExitStack() as stack:
            def peer(user, **options):
                return stack.enter_context(closing(Peer(user, password, port, **options)))

            observer = peer("observer-" + FIRST)
            observer.client.on_message = lambda c, u, msg: observer.messages.put((msg.payload, msg.qos, msg.retain))
            observer.subscribe(availability)
            cube = peer(FIRST, founder_session=True)
            self.assertEqual(cube.subscribe(command, qos=0), [0])
            cube.publish(availability, b"online", retain=True, qos=0)
            self.assertEqual(observer.messages.get(timeout=5), (b"online", 0, False))
            # Close TCP without MQTT DISCONNECT, as the firmware does on loss of usable Wi-Fi.
            cube.client.socket().shutdown(socket.SHUT_RDWR)
            self.assertEqual(observer.messages.get(timeout=5), (b"offline", 1, False))
            fresh = peer("founder-homeassistant")
            fresh.subscribe(availability)
            self.assertEqual(fresh.messages.get(timeout=5), (availability, b"offline", True))

            operator = peer("operator-" + FIRST)
            operator.publish(command, b"during-outage")
            restored = peer(FIRST, founder_session=True)
            self.assertEqual(restored.subscribe(command, qos=0), [0])
            operator.publish(command, b"live-sentinel")
            self.assertEqual(restored.messages.get(timeout=5), (command, b"live-sentinel", False))
            restored.publish(availability, b"online", retain=True, qos=0)
            self.assertEqual(fresh.messages.get(timeout=5), (availability, b"online", False))

    def test_only_exact_distinct_founder_ids(self):
        for ids in ([], [FIRST, FIRST], ["grova-core-+"], [FIRST + "\n"], [SECOND.lower()]):
            with self.subTest(ids=ids), self.assertRaises(ValueError):
                render_acl(ids)

    def test_discovery_entities(self):
        ids = set()
        for cube in (FIRST, SECOND):
            payload = discovery_payload(cube)
            self.assertEqual(payload["device"]["identifiers"], [cube])
            self.assertEqual(set(payload["components"]), {"temperature_c", "humidity_pct", "pressure_hpa", "co2_ppm", "lux"})
            for key, component in payload["components"].items():
                self.assertEqual(component["platform"], "sensor")
                self.assertEqual(component["state_topic"], f"grova/v1/cubes/{cube}/telemetry")
                self.assertEqual(component["availability_topic"], f"grova/v1/cubes/{cube}/availability")
                self.assertIn(f".get('{key}')", component["value_template"])
                self.assertNotIn(component["unique_id"], ids)
                ids.add(component["unique_id"])
        with self.assertRaises(ValueError):
            discovery_payload("grova-core-#")
        self.assertNotIn("homeassistant", render_acl([FIRST, SECOND]))

    def test_virtual_discovery_subscription(self):
        topic = f"grova/v1/cubes/{FIRST}/virtual-signals"
        other = f"grova/v1/cubes/{SECOND}/virtual-signals"
        ids = [FIRST, SECOND]
        base = render_acl(ids, home_assistant=True)
        self.assertNotIn(topic, base.split("user founder-homeassistant\n")[1])
        enabled = render_acl(ids, home_assistant=True, ha_virtual_signals=[FIRST])
        before, after = (text.split("user founder-homeassistant\n") for text in (base, enabled))
        self.assertEqual(before[0], after[0])
        self.assertEqual(after[1].replace(f"topic read {topic}\n", ""), before[1])
        self.assertNotIn(other, after[1])
        for selected in ([FIRST, FIRST], ["grova-core-000000000000"], ["+"]):
            with self.assertRaises(ValueError):
                render_acl(ids, home_assistant=True, ha_virtual_signals=selected)
        with self.assertRaises(ValueError):
            render_acl(ids, ha_virtual_signals=[FIRST])

        with broker_fixture(ha_virtual_signals=[FIRST]) as (directory, port, password, _):
            with broker(directory, port), ExitStack() as clients:
                publisher = Peer(FIRST, password, port)
                clients.callback(publisher.close)
                reader = Peer("founder-homeassistant", password, port)
                clients.callback(reader.close)
                reader.subscribe(topic)
                packet = b'{"version":1,"revision":4,"settings_ok":true,"items":[]}'
                self.assertEqual(publisher.publish(topic, packet), 0)
                self.assertEqual(reader.messages.get(timeout=5), (topic, packet, False))

    def test_two_controllers_and_operator_and_observer_permissions(self):
        with broker_fixture() as (directory, port, password, users):
            base = "grova/v1/cubes/" + FIRST + "/"
            other = "grova/v1/cubes/" + SECOND + "/"
            with broker(directory, port):
                with ExitStack() as clients:
                    def client(name):
                        peer = Peer(name, password, port)
                        clients.callback(peer.close)
                        return peer

                    cube, neighbour, operator, observer = map(client, users)
                    writer, reader = client("founder-discovery"), client("founder-homeassistant")
                    topics = [f"homeassistant/device/{name}/config" for name in (FIRST, SECOND)]
                    configs = [json.dumps(discovery_payload(name)).encode() for name in (FIRST, SECOND)]
                    reader.subscribe("homeassistant/device/+/config")
                    for topic, payload in zip(topics, configs):
                        self.assertEqual(writer.publish(topic, payload, retain=True), 0)
                        self.assertEqual(reader.messages.get(timeout=5), (topic, payload, False))
                    self.assertEqual(writer.publish(topics[0], b"", retain=True), 0)
                    self.assertEqual(reader.messages.get(timeout=5), (topics[0], b"", False))
                    after_removal = client("founder-homeassistant")
                    after_removal.subscribe("homeassistant/device/+/config")
                    self.assertEqual(after_removal.messages.get(timeout=5), (topics[1], configs[1], True))
                    for peer, topic in ((writer, base + "command"), (reader, base + "command"),
                                        (reader, topics[0]), (cube, topics[0])):
                        self.assertEqual(peer.publish(topic), 0x87)
                    reader.subscribe(base + "telemetry")
                    self.assertEqual(cube.publish(base + "telemetry"), 0)
                    self.assertEqual(reader.messages.get(timeout=5), (base + "telemetry", b"fixture", False))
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
