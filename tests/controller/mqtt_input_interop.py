"""Exchange external readings between a Linux-hosted Founder network module and Mosquitto."""

from contextlib import closing, contextmanager, ExitStack
import json
import os
from pathlib import Path
import select
import ssl
from queue import Queue
import subprocess
import tempfile
import time
import unittest

from mqtt_acl_test import FIRST, SECOND, Peer, broker, broker_fixture, tls_listener
from founder_share_input import Route


ROOT = Path(__file__).resolve().parents[2]


def build_peer(binary, paired=False):
    deps = ROOT / ".pio/libdeps/grova_founder_s3"
    pubsub = deps / "PubSubClient/src"
    host = Path("tests/controller/mqtt_host")
    profile = (["-DGROVA_PAIRED_ACCESS=1", "src/controller/access.cpp", "-lsodium"]
               if paired else ["src/controller/devices.cpp", "src/controller/i2c_bus.cpp"])
    subprocess.run([
        "g++", "-std=c++17", "-O1", "-DARDUINOJSON_ENABLE_ARDUINO_STRING=1", "-DARDUINOJSON_ENABLE_STD_STRING=1",
        "-DARDUINOJSON_ENABLE_ARDUINO_STREAM=0", "-DARDUINOJSON_ENABLE_ARDUINO_PRINT=0", "-DARDUINOJSON_ENABLE_PROGMEM=0",
        "-include", str(host / "compat.h"), "-I" + str(host), "-I" + str(pubsub), "-Itests/controller/tls_host",
        "-Itests/controller/include", "-Itests/host/include", "-Itests/host/wifi_include", "-Isrc", "-Iinclude",
        "-I" + str(deps / "ArduinoJson/src"), str(host / "input_peer.cpp"), str(pubsub / "PubSubClient.cpp"),
        "src/controller/network.cpp", "src/controller/mqtt_tls.cpp", "src/modules/signal_registry.cpp",
        *profile,
        "-lmbedtls", "-lmbedx509", "-lmbedcrypto", "-o", str(binary),
    ], cwd=ROOT, check=True)


class NativeMqttPeer(unittest.TestCase):
    paired = False

    @classmethod
    def setUpClass(cls):
        build = tempfile.TemporaryDirectory()
        cls.addClassCleanup(build.cleanup)
        cls.binary = Path(build.name) / "input-peer"
        build_peer(cls.binary, cls.paired)

    @contextmanager
    def founder(self, directory, port, password, cube, **fixture):
        process = subprocess.Popen([str(self.binary), str(port)], stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                                   text=True, env={**os.environ, **fixture, "FIXTURE_ID": cube, "FIXTURE_PASS": password,
                                                   "FIXTURE_CA": str(directory / "ca.pem")})
        def step(command="step"):
            process.stdin.write(command + "\n")
            process.stdin.flush()
            self.assertTrue(select.select([process.stdout], [], [], 6)[0], "Founder peer timed out")
            return json.loads(process.stdout.readline())
        try:
            yield step
        finally:
            process.stdin.close()
            try:
                process.wait(timeout=5)
            except subprocess.TimeoutExpired:
                process.kill()
                process.wait()
            process.stdout.close()
        self.assertEqual(process.returncode, 0)

    def wait_for(self, step, predicate):
        deadline = time.monotonic() + 4
        while time.monotonic() < deadline:
            status = step()
            if predicate(status):
                return status
            time.sleep(.01)
        self.fail(f"Missing expected status, last input was {status.get('inputs')}")


class ExternalInputInterop(NativeMqttPeer):
    @staticmethod
    def value(status):
        return status["inputs"][0]["value"]

    def test_shared_sensor_survives_source_partition(self):
        route = Route(FIRST, SECOND, "room", "SHT4x@ch0/0x44", "climate.humidity_pct")
        with broker_fixture(inputs=[(FIRST, "room")], automation_shares=[(FIRST, SECOND, "room")]) as fixture:
            directory, port, password, _ = fixture
            secure = tls_listener(directory)
            with broker(directory, port), ExitStack() as stack:
                relay = route.client(password, ssl.create_default_context(cafile=str(directory / "ca.pem")))
                ready = Queue()
                relay.on_subscribe = lambda c, u, mid, codes, props: ready.put(codes)
                relay.connect("localhost", secure)
                relay.loop_start()
                stack.callback(relay.loop_stop)
                stack.callback(relay.disconnect)
                self.assertFalse(ready.get(timeout=5)[0].is_failure)
                b = stack.enter_context(self.founder(directory, secure, password, SECOND))
                self.wait_for(b, lambda s: s["connected"])
                a = stack.enter_context(self.founder(directory, secure, password, FIRST))
                def exchange():
                    a()
                    return b()
                self.wait_for(exchange, lambda s: self.value(s) == 60)
                self.assertFalse(a("down")["connected"])
                missing = b("expire")
                self.assertTrue(missing["connected"])
                self.assertIsNone(self.value(missing))
                self.assertEqual(missing["rule_demand"], 35)
                time.sleep(1.1)  # Distinct whole-second measurement after recovery.
                a("humid")
                a("up")
                recovered = self.wait_for(exchange, lambda s: self.value(s) == 82)
                self.assertNotEqual(recovered["rule_demand"], 35)
                self.assertIsNone(self.value(a()))

    def test_two_founders_keep_same_input_id_isolated(self):
        cubes = (FIRST, SECOND)
        with broker_fixture([(cube, "room") for cube in cubes]) as (directory, port, password, _):
            secure = tls_listener(directory)
            with broker(directory, port), ExitStack() as stack:
                a, b = [stack.enter_context(self.founder(directory, secure, password, cube)) for cube in cubes]
                senders = [stack.enter_context(closing(Peer(f"input-{cube}-room", password, port))) for cube in cubes]
                for peer in (a, b):
                    self.wait_for(peer, lambda s: s["connected"])
                def publish(index, epoch, value):
                    packet = json.dumps({"v": 1, "epoch_s": epoch, "unit": "%", "value": value}).encode()
                    topic = f"grova/v1/cubes/{cubes[index]}/input/room"
                    self.assertLess(senders[index].publish(topic, packet), 0x80)
                epoch = int(time.time()) - 2
                publish(0, epoch, 20)
                self.wait_for(a, lambda s: self.value(s) == 20)
                self.assertIsNone(self.value(b()))
                publish(1, epoch, 91)
                self.wait_for(b, lambda s: self.value(s) == 91)
                self.assertEqual(self.value(a()), 20)
                self.assertEqual(a("down")["rule_demand"], 35)
                publish(1, epoch + 1, 85)
                self.wait_for(b, lambda s: self.value(s) == 85)
                self.assertIsNone(self.value(a("up")))
                publish(0, epoch + 1, 50)
                self.wait_for(a, lambda s: self.value(s) == 50)
                self.assertEqual(self.value(b()), 85)

    def test_private_tls_sensor_lifecycle(self):
        with broker_fixture([(FIRST, "room")]) as (directory, port, password, _):
            secure = tls_listener(directory)
            topic = f"grova/v1/cubes/{FIRST}/input/room"
            with broker(directory, port) as mosquitto, closing(Peer(f"input-{FIRST}-room", password, port)) as sender:
                epoch = int(time.time()) - 3
                def publish(when, value, retained=False):
                    payload = json.dumps({"v": 1, "epoch_s": when, "unit": "%", "value": value}).encode()
                    self.assertLess(sender.publish(topic, payload, retain=retained), 0x80)
                publish(epoch, 80, retained=True)
                with self.founder(directory, secure, password, FIRST) as step:
                    first = self.wait_for(step, lambda s: s["input_drops"] == 1)
                    self.assertTrue(first["tls"])
                    self.assertIsNone(self.value(first))
                    publish(epoch + 1, 0)
                    self.wait_for(step, lambda s: self.value(s) == 0)
                    publish(epoch + 1, 99)
                    self.assertEqual(self.value(self.wait_for(step, lambda s: s["input_drops"] == 2)), 0)
                    self.assertIsNone(self.value(step("down")))
                    self.assertIsNone(self.value(step("up")))
                    self.wait_for(step, lambda s: s["input_drops"] == 3)
                    publish(epoch + 2, 42)
                    accepted = self.wait_for(step, lambda s: self.value(s) == 42)
                    self.assertNotEqual(accepted["rule_reason"], "SENSOR_MISSING")
                    expired = step("expire")
                    self.assertIsNone(self.value(expired))
                    self.assertEqual(expired["rule_demand"], 35)
                    publish(epoch + 3, 51)
                    self.wait_for(step, lambda s: self.value(s) == 51)
                    mosquitto.terminate()
                    mosquitto.wait(timeout=5)
                    lost = self.wait_for(step, lambda s: self.value(s) is None)
                    self.assertEqual((lost["rule_reason"], lost["rule_demand"]), ("SENSOR_MISSING", 35))
                    with broker(directory, port), closing(Peer(f"input-{FIRST}-room", password, port)) as recovered:
                        step("up")
                        self.wait_for(step, lambda s: s["connected"])
                        stamp = max(int(time.time()), epoch + 4)
                        while time.time() < stamp:
                            time.sleep(.05)
                        packet = json.dumps({"v": 1, "epoch_s": stamp, "unit": "%", "value": 50}).encode()
                        self.assertLess(recovered.publish(topic, packet), 0x80)
                        restored = self.wait_for(step, lambda s: self.value(s) == 50)
                        self.assertEqual(restored["rule_demand"], 0)



if __name__ == "__main__":
    unittest.main()
