"""Publish a sensor capability and its measured JSON lines to a private Founder broker."""

import argparse
import json
import os
import ssl
import sys
from threading import Event
import time

from founder_mqtt_acl import validate_ids
from founder_sensor_contract import GATEWAY_CONVERSIONS, SIGNALS, node_input_id, unique_fields


class SensorNode:
    def __init__(self, cube, node, signal, input_unit=None):
        validate_ids([cube])
        sensor = node_input_id(node, signal)
        unit, low, high = SIGNALS[signal]
        self.input_unit = unit if input_unit is None else input_unit
        alternatives = GATEWAY_CONVERSIONS.get(signal, {})
        self.conversion = alternatives.get(self.input_unit)
        if self.input_unit != unit and self.conversion is None:
            choices = ", ".join([unit, *alternatives])
            raise ValueError(f"Choose one of these sampler units for {signal}: {choices}")
        base = f"grova/v1/cubes/{cube}"
        self.descriptor = {"v": 1, "cube_id": cube, "node_id": node, "input_id": sensor, "signal": signal,
                           "unit": unit, "minimum": low, "maximum": high, "timeout_ms": 10000,
                           "min_publish_interval_ms": 2000, "topic": f"{base}/input/{sensor}"}
        self.descriptor_topic = f"{base}/nodes/{sensor}/descriptor"
        self.user = f"node-{cube}-{sensor}"
        self.last_epoch = 0
        self.last_send = -float("inf")

    def send(self, client, line, now, monotonic):
        import paho.mqtt.client as mqtt

        if len(line) > 512 or monotonic - self.last_send < 2:
            return
        try:
            row = json.loads(line, object_pairs_hook=unique_fields)
        except (ValueError, RecursionError):
            return
        desc = self.descriptor
        if not isinstance(row, dict) or row.keys() != {"v", "node_id", "signal", "quality", "epoch_s", "unit", "value"}:
            return
        epoch, value = row["epoch_s"], row["value"]
        if (type(row["v"]) is not int or row["v"] != 1 or row["quality"] != "OK" or
                row["node_id"] != desc["node_id"] or row["signal"] != desc["signal"] or row["unit"] != self.input_unit or
                type(epoch) is not int or not self.last_epoch < epoch <= min(now, 0xffffffff) or now - epoch >= 9 or
                type(value) not in (int, float)):
            return
        if self.conversion:
            try:
                value = self.conversion.convert(value)
            except OverflowError:  # A valid JSON integer can exceed the float range.
                return
        if not desc["minimum"] <= value <= desc["maximum"]:
            return
        data = json.dumps({"v": 1, "epoch_s": epoch, "unit": desc["unit"], "value": value}, allow_nan=False)
        info = client.publish(desc["topic"], data, qos=0, retain=False)
        if info.rc == mqtt.MQTT_ERR_SUCCESS:
            self.last_epoch, self.last_send = epoch, monotonic

    def run(self, host, port, ca, password, stream, withdraw):
        import paho.mqtt.client as mqtt

        client = mqtt.Client(mqtt.CallbackAPIVersion.VERSION2, client_id=self.user, protocol=mqtt.MQTTv5)
        client.username_pw_set(self.user, password)
        client.tls_set_context(ssl.create_default_context(cafile=ca))
        client.reconnect_delay_set(1, 30)
        client.max_queued_messages_set(1)
        ready, answered = Event(), Event()
        descriptor_mid = None

        def connected(c, userdata, flags, reason, properties):
            nonlocal descriptor_mid
            if reason.is_failure:
                answered.set()
                return
            payload = b"" if withdraw else json.dumps(self.descriptor).encode()
            info = c.publish(self.descriptor_topic, payload, qos=1, retain=True)
            if info.rc == mqtt.MQTT_ERR_SUCCESS:
                descriptor_mid = info.mid

        def published(c, userdata, mid, reason, properties):
            if mid == descriptor_mid:
                if not reason.is_failure:
                    ready.set()
                answered.set()

        client.on_connect = connected
        client.on_publish = published
        client.on_disconnect = lambda *args: ready.clear()
        client.connect(host, port, keepalive=30)
        client.loop_start()
        try:
            if not answered.wait(10) or not ready.is_set():
                raise ValueError("Broker did not acknowledge the node descriptor")
            if withdraw:
                return
            while line := stream.readline(513):
                if len(line) > 512:
                    raise ValueError("Sampler line exceeds 512 bytes")
                if ready.is_set():
                    self.send(client, line, int(time.time()), time.monotonic())
        finally:
            client.disconnect()
            client.loop_stop()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("action", choices=("describe", "run", "withdraw"))
    parser.add_argument("cube")
    parser.add_argument("node")
    parser.add_argument("signal", choices=SIGNALS)
    parser.add_argument("--host")
    parser.add_argument("--port", type=int, default=8883)
    parser.add_argument("--ca")
    alternatives = ", ".join(f"{signal} ({', '.join(units)})" for signal, units in GATEWAY_CONVERSIONS.items())
    parser.add_argument("--input-unit", help="Sampler unit for run only. Defaults to the wire unit. "
                        f"Supported alternatives: {alternatives}.")
    args = parser.parse_args()
    if args.input_unit is not None and args.action != "run":
        parser.error("--input-unit applies only to run")
    try:
        sensor = SensorNode(args.cube, args.node, args.signal, args.input_unit)
        if args.action == "describe":
            print(json.dumps(sensor.descriptor, indent=2))
            return
        password = os.environ.get("GROVA_NODE_PASSWORD")
        if not args.host or not args.ca or not password:
            parser.error("Supply --host, --ca and GROVA_NODE_PASSWORD")
        sensor.run(args.host, args.port, args.ca, password, sys.stdin.buffer, args.action == "withdraw")
    except ModuleNotFoundError as error:
        if error.name != "paho":
            raise
        parser.exit(1, "Install paho-mqtt==2.1.0 to publish or withdraw sensor readings.\n")
    except (ValueError, OSError, RuntimeError) as error:
        parser.exit(1, f"{error}\n")
    except KeyboardInterrupt:
        pass


if __name__ == "__main__":
    main()
