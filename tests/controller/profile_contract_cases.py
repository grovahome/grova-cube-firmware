"""The same portable profile bytes go through the CI validator and Founder preview tests."""

import copy
import json
from pathlib import Path


HOST_FIRMWARE_VERSION = "v1.1.0"
PROFILE_BYTES = 12 * 1024
ROOT = Path(__file__).resolve().parents[2]


def profile_cases():
    seed = json.loads((ROOT / "profiles/examples/temperature-ventilation.json").read_text(encoding="utf-8"))

    def encode(profile):
        return json.dumps(profile, ensure_ascii=False, separators=(",", ":")).encode("utf-8")

    raw = encode(seed)
    yield "valid", raw, 200, 200
    yield "maximum-file-bytes", raw.ljust(PROFILE_BYTES), 200, 200
    # The import envelope checks its own length and the compact nested object.
    yield "over-maximum-file-bytes", raw.ljust(PROFILE_BYTES + 1), 413, 200
    yield "older-unknown-schema", encode({**seed, "schema_version": 0}), 400, 400
    yield "newer-unknown-schema", encode({**seed, "schema_version": 2}), 400, 400
    yield "current-firmware", encode({**seed, "minimum_firmware_version": HOST_FIRMWARE_VERSION}), 200, 200
    yield "wrong-firmware", encode({**seed, "minimum_firmware_version": "v0.0.0"}), 400, 400
    yield "license-missing", encode({key: value for key, value in seed.items() if key != "license"}), 400, 400
    yield "unknown-field", encode({**seed, "extra": True}), 400, 400
    yield "unicode-text-limit", encode({**seed, "name": "ä" * 80}), 200, 200
    yield "unicode-text-over-limit", encode({**seed, "name": "ä" * 81}), 400, 400
    yield "duplicate-key", b'{"\\u0069d":"repeated",' + raw[1:], 400, 400
    yield "byte-order-mark", b"\xef\xbb\xbf" + raw, 400, 400
    yield "invalid-utf8", raw.replace(b'"GROVA"', b'"\x80"'), 400, 400
    yield "unpaired-surrogate", raw.replace(b'"GROVA"', b'"\\ud800"'), 400, 400

    sensors = seed["sensor_roles"]
    reference = sensors["air_temperature"]
    extra_roles = {f"extra_{number}": {**reference, "required": False} for number in range(15)}
    maximum = {**seed, "sensor_roles": {**sensors, **extra_roles}}
    yield "maximum-sensor-roles", encode(maximum), 200, 200
    maximum["sensor_roles"]["extra_last"] = reference
    yield "over-maximum-sensor-roles", encode(maximum), 400, 400

    portable = copy.deepcopy(seed)
    automation = portable["automation"]["exhaust_fan"]
    rule = automation["rules"][0]
    automation["fallback_percent"] = 0.0
    rule["delay_s"] = 300.0
    yield "portable-integral-values", encode(portable), 200, 200
    rule["delay_s"] = 300.5
    yield "fractional-delay", encode(portable), 400, 400
    rule["delay_s"] = True
    yield "boolean-delay", encode(portable), 400, 400
    rule["delay_s"] = 0
    rule["sensor_role"] = "undeclared"
    yield "unresolved-role", encode(portable), 400, 400
    rule["sensor_role"] = "air_temperature"
    rule["hysteresis"] = rule["band"] + 0.001
    yield "hysteresis-exceeds-band", encode(portable), 400, 400
