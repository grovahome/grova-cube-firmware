"""Run paired MQTT through the native network loop with a simulated broker and disposable keys."""

import json
from pathlib import Path
import subprocess
import sys

from cryptography.hazmat.primitives.asymmetric.ed25519 import Ed25519PrivateKey

ROOT = Path(__file__).resolve().parents[2]
sys.path[:0] = [str(ROOT / "tools"), str(ROOT / "tests")]
from host_build import build_directory
from paired_mqtt_command import public_hex, sign_command


def main():
    with build_directory("grova-paired-network-") as temp:
        binary = temp / "paired-network"
        subprocess.run([
            "g++", "-std=c++17", "-Wall", "-Wextra", "-DGROVA_PAIRED_ACCESS=1",
            "-DARDUINOJSON_ENABLE_ARDUINO_STRING=1", "-DARDUINOJSON_ENABLE_ARDUINO_STREAM=0",
            "-DARDUINOJSON_ENABLE_ARDUINO_PRINT=0", "-DARDUINOJSON_ENABLE_PROGMEM=0",
            "-Itests/controller/include", "-Itests/host/include", "-Itests/host/wifi_include",
            "-Isrc", "-Iinclude", "-I.pio/libdeps/grova_founder_s3_access/ArduinoJson/src",
            "tests/controller/network_test.cpp", "src/controller/network.cpp", "src/controller/access.cpp",
            "src/controller/timed_digital.cpp", "src/modules/signal_registry.cpp", "-lsodium", "-o", binary,
        ], cwd=ROOT, check=True)
        operator = Ed25519PrivateKey.generate()
        admin = Ed25519PrivateKey.generate()

        def fixture(name, key, slot, counter, boot="0001020304050607", targets=False):
            fields = (dict(cmd="set_targets", temperature_c=27, humidity_pct=63)
                      if targets else dict(cmd="stop_all"))
            body = json.dumps(dict(fields, cmd_id=name, boot_session_id=boot, expires_at_s=1796731240)).encode()
            context = (key, "grova-core-563412000000", boot, slot, counter)
            if name == "stop":  # Maximum frame spans several receive passes.
                body += b" " * (4096 - len(sign_command(*context, body)) - 2) + b"\r\n"
            (temp / name).write_bytes(sign_command(*context, body))

        fixture("old-boot", operator, 4, 1, boot="0001020304050606")
        fixture("other-key", Ed25519PrivateKey.generate(), 4, 1)
        fixture("stop", operator, 4, 1)
        fixture("denied", operator, 4, 2, targets=True)
        fixture("targets", admin, 8, 1, targets=True)
        fixture("revoked", admin, 8, 2)
        subprocess.run([binary, "paired", public_hex(operator), public_hex(admin), temp], cwd=ROOT, check=True)


if __name__ == "__main__":
    main()
