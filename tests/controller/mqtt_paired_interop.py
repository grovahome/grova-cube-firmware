"""Send a signed stop to the native paired network peer over loopback Mosquitto TLS."""

import json
from queue import Queue
import time
import unittest

from cryptography.hazmat.primitives.asymmetric.ed25519 import Ed25519PrivateKey
import paho.mqtt.client as mqtt

from mqtt_acl_test import FIRST, broker, broker_fixture, tls_listener
from mqtt_input_interop import NativeMqttPeer
from paired_mqtt_command import public_hex, sign_command


class PairedCommandInterop(NativeMqttPeer):
    paired = True

    def test_operator_stop_replay_and_settings_denial(self):
        key = Ed25519PrivateKey.generate()
        base = f"grova/v1/cubes/{FIRST}"
        boot = "0001020304050607"
        with broker_fixture() as (directory, port, password, _):
            secure = tls_listener(directory)
            with broker(directory, port), self.founder(directory, secure, password, FIRST,
                                                       FIXTURE_PUBLIC_KEY=public_hex(key)) as step:
                self.assertTrue(self.wait_for(step, lambda s: s["connected"])["tls"])
                sender = mqtt.Client(mqtt.CallbackAPIVersion.VERSION2, protocol=mqtt.MQTTv5)
                sender.username_pw_set("operator-" + FIRST, password)
                sender.tls_set(ca_certs=str(directory / "ca.pem"))
                subscribed, replies = Queue(), Queue()
                sender.on_subscribe = lambda c, u, mid, codes, props: subscribed.put(codes[0])
                sender.on_message = lambda c, u, msg: replies.put((msg.retain, json.loads(msg.payload)))
                sender.connect("localhost", secure)
                sender.loop_start()
                try:
                    sender.subscribe(base + "/ack")
                    self.assertFalse(subscribed.get(timeout=5).is_failure)

                    def frame(number, name, **fields):
                        body = dict(fields, cmd_id=name, boot_session_id=boot, expires_at_s=int(time.time()) + 60)
                        return sign_command(key, FIRST, boot, 4, number, json.dumps(body).encode())

                    def publish(payload):
                        packet = sender.publish(base + "/command", payload, qos=1, retain=False)
                        packet.wait_for_publish(timeout=5)
                        self.assertTrue(packet.is_published())

                    stop = frame(1, "stop", cmd="stop_all")
                    publish(stop)
                    self.wait_for(step, lambda s: s["stops"] == 1)
                    retained, ack = replies.get(timeout=5)
                    self.assertEqual((retained, ack["ok"], ack["cmd_id"]), (False, True, "stop"))
                    publish(stop)
                    self.wait_for(step, lambda s: s["command_frame_drops"] == 1)
                    publish(frame(2, "settings", cmd="set_targets", temperature_c=27, humidity_pct=63))
                    status = self.wait_for(step, lambda s: s["denials"] == 1)
                    self.assertEqual((status["stops"], status["command_ack_failures"]), (1, 0))
                    retained, ack = replies.get(timeout=5)
                    self.assertEqual((retained, ack["ok"], ack["error"]), (False, False, "ACCESS_ROLE"))
                    self.assertNotIn("cmd_id", ack)
                finally:
                    sender.disconnect()
                    sender.loop_stop()


if __name__ == "__main__":
    unittest.main()
