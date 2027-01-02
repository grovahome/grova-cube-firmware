"""Relay one explicitly selected physical Founder reading to another Core's MQTT input."""

import argparse
import json
import os
import re
import ssl
import time

import paho.mqtt.client as mqtt

from founder_mqtt_acl import render_acl
from founder_sensor_contract import SENSOR_BOUNDS, SIGNALS, unique_fields


class Route:
    def __init__(self, source, target, input_id, sensor, signal):
        render_acl([source, target], shares=[(source, target, input_id)])
        if not re.fullmatch(r"[A-Za-z0-9_-]+@(?:ch[0-7]|root[01])/0x[0-9A-Fa-f]{2}", sensor):
            raise ValueError("Select a physical source from Founder status")
        if signal not in SIGNALS:
            raise ValueError("Unsupported MQTT input signal")
        self.model = sensor.partition("@")[0]
        self.unit, self.low, self.high = SIGNALS[signal]
        if self.model in SENSOR_BOUNDS:
            quantity, self.low, self.high = SENSOR_BOUNDS[self.model]
            if signal != quantity:
                raise ValueError("Selected sensor does not provide that measurement")
        self.source = source
        self.sensor = sensor
        self.signal = signal
        self.read_topic = f"grova/v1/cubes/{source}/telemetry"
        self.write_topic = f"grova/v1/cubes/{target}/input/{input_id}"
        self.user = f"share-{target}-{input_id}"
        self.last_sent = 0

    def forward(self, client, message, now):
        if message.topic != self.read_topic or message.retain or len(message.payload) > 32768:
            return
        try:
            data = json.loads(message.payload, object_pairs_hook=unique_fields)
        except (ValueError, RecursionError):
            return
        if not isinstance(data, dict) or data.get("cube_id") != self.source or data.get("time_synced") is not True:
            return
        epoch, rows = data.get("epoch_s"), data.get("signals")
        if type(epoch) is not int or not 0 < epoch <= min(now, 0xffffffff) or not isinstance(rows, list):
            return
        matches = [r for r in rows if isinstance(r, dict) and r.get("id") == self.signal]
        if len(matches) != 1:
            return
        row = matches[0]
        age, value = row.get("age_ms"), row.get("value")
        if (row.get("source") != self.sensor or row.get("valid") is not True or row.get("quality") != "OK"
                or row.get("unit") != self.unit or type(age) is not int or not 0 <= age < 10000
                or type(value) not in (int, float) or not self.low <= value <= self.high
                or (self.model == "VL53L0X" and value != int(value))):
            return
        # Round toward the older second. Delivery and reconnect must never renew the reading.
        measured = epoch - (age + 999) // 1000
        if measured <= self.last_sent or now - measured >= 9:
            return
        packet = json.dumps({"v": 1, "epoch_s": measured, "unit": self.unit, "value": value}, allow_nan=False)
        if client.publish(self.write_topic, packet, qos=0, retain=False).rc == mqtt.MQTT_ERR_SUCCESS:
            self.last_sent = measured

    def client(self, password, context):
        client = mqtt.Client(mqtt.CallbackAPIVersion.VERSION2, client_id=self.user, clean_session=True)
        client.username_pw_set(self.user, password)
        client.tls_set_context(context)
        client.reconnect_delay_set(1, 30)

        def subscribe(connection, userdata, flags, reason, properties):
            if not reason.is_failure:
                connection.subscribe(self.read_topic, qos=0)

        client.on_connect = subscribe
        client.on_message = lambda connection, userdata, msg: self.forward(connection, msg, int(time.time()))
        return client


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source")
    parser.add_argument("target")
    parser.add_argument("input_id")
    parser.add_argument("sensor")
    parser.add_argument("signal", choices=SIGNALS)
    parser.add_argument("--host", required=True)
    parser.add_argument("--port", type=int, default=8883)
    parser.add_argument("--ca", required=True)
    args = parser.parse_args()
    password = os.environ.get("GROVA_SHARE_PASSWORD")
    if not password:
        parser.error("Set GROVA_SHARE_PASSWORD for the configured relay account")
    try:
        route = Route(args.source, args.target, args.input_id, args.sensor, args.signal)
        client = route.client(password, ssl.create_default_context(cafile=args.ca))
        client.connect_async(args.host, args.port, keepalive=30)
        client.loop_forever(retry_first_connection=True)
    except (ValueError, OSError) as error:
        parser.exit(1, f"{error}\n")
    except KeyboardInterrupt:
        client.disconnect()


if __name__ == "__main__":
    main()
