"""The same portable profile bytes go through the CI validator and Founder preview tests."""

import copy
import json
import random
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
    schema = json.loads((ROOT / "profiles/schema.json").read_text(encoding="utf-8"))
    quantities = set(schema["$defs"]["sensor"]["properties"]["quantity"]["enum"])
    physical = {"climate.temperature_c", "climate.humidity_pct", "climate.co2_ppm", "climate.pressure_hpa", "light.lux"}
    assert physical.issubset(quantities) and len(quantities - physical) == 14
    for quantity in sorted((quantities - physical) | {"climate.unknown", "light.uv_index"}):
        profile = copy.deepcopy(seed)
        profile["sensor_roles"]["air_temperature"]["quantity"] = quantity
        # The contract fixture only binds a physical thermometer.
        yield "role-" + quantity, encode(profile), 200 if quantity in quantities else 400, 400
    yield "maximum-file-bytes", raw.ljust(PROFILE_BYTES), 200, 200
    # The import envelope checks its own length and the compact nested object.
    yield "over-maximum-file-bytes", raw.ljust(PROFILE_BYTES + 1), 413, 200
    yield "older-unknown-schema", encode({**seed, "schema_version": 0}), 400, 400
    yield "newer-unknown-schema", encode({**seed, "schema_version": 3}), 400, 400
    preset = {"widget.climate": True, "widget.schedule": False, "widget.resources": True,
              "widget.metrics": True, "widget.trends": False, "widget.alerts": False,
              "widget.profiles": True, "widget.zones": True}
    yield "schema2-view", encode({**seed, "schema_version": 2, "overview": preset}), 200, 200
    yield "schema1-view", encode({**seed, "overview": preset}), 400, 400
    yield "schema1-null-view", encode({**seed, "overview": None}), 400, 400
    yield "schema2-missing-view", encode({**seed, "schema_version": 2}), 400, 400
    for label, overview in (("empty", {}), ("list", []), ("null", None), ("unknown", {"widget.other": True}),
                            ("numeric", {"widget.climate": 1}), ("string", {"widget.schedule": "false"})):
        yield "schema2-view-" + label, encode({**seed, "schema_version": 2, "overview": overview}), 400, 400
    phase = {"id": "observe", "minimum_active_s": 60}
    phases = {"schema_version": 2, "phases": [phase]}
    yield "schema2-phase-only", encode({**seed, **phases}), 200, 200
    yield "schema2-view-and-phases", encode({**seed, **phases, "overview": preset}), 200, 200
    yield "schema1-phases", encode({**seed, "phases": [phase]}), 400, 400
    for label, plan in (("duplicate", [phase, {**phase, "minimum_active_s": 0}]), ("empty", []),
                        ("many", [{**phase, "id": f"phase-{n}"} for n in range(17)]),
                        ("unknown", [{**phase, "action": "start"}]), ("bad-id", [{**phase, "id": "a/b"}]),
                        ("negative", [{**phase, "minimum_active_s": -1}]),
                        ("fraction", [{**phase, "minimum_active_s": .5}]),
                        ("overlong", [{**phase, "minimum_active_s": 31622401}])):
        yield "schema2-phase-" + label, encode({**seed, "schema_version": 2, "phases": plan}), 400, 400
    zoned = {**seed, "schema_version": 2,
             "device_roles": {**seed["device_roles"], "reserve_fan": {**seed["device_roles"]["exhaust_fan"], "required": False}},
             "zones": {"north": {"devices": ["exhaust_fan"], "sensors": ["air_temperature"]},
                       "south": {"devices": ["reserve_fan"], "sensors": ["air_temperature"]}}}
    yield "schema2-two-zones", encode(zoned), 200, 200
    separate = copy.deepcopy(zoned)
    separate["sensor_roles"]["south_temperature"] = {**seed["sensor_roles"]["air_temperature"], "required": False}
    separate["zones"]["south"]["sensors"] = ["south_temperature"]
    separate["automation"]["reserve_fan"] = copy.deepcopy(seed["automation"]["exhaust_fan"])
    separate["automation"]["reserve_fan"]["rules"][0].update(sensor_role="south_temperature", target=19)
    yield "schema2-separate-zone-rules", encode(separate), 200, 200
    # One complete descriptor goes through the validator and both HTTP previews.
    combined = {**separate, "overview": preset, "minimum_firmware_version": HOST_FIRMWARE_VERSION,
                "phases": [{"id": f"stage-{i}", "minimum_active_s": 31622400 if i == 15 else 0}
                           for i in range(16)]}
    yield "schema2-complete", encode(combined), 200, 200
    for kind, role in (("sensor_roles", "south_temperature"), ("device_roles", "reserve_fan")):
        required = copy.deepcopy(combined)
        required[kind][role]["required"] = True
        yield "schema2-unbound-" + role, encode(required), 200, 400
    switch = copy.deepcopy(combined)
    switch["device_roles"]["exhaust_fan"]["capability"] = "switch"
    yield "schema2-missing-switch", encode(switch), 200, 400
    for name, path in (("phase", ("phases", 15)), ("zone", ("zones", "south")),
                       ("view", ("overview",)), ("rule", ("automation", "reserve_fan", "rules", 0)),
                       ("device", ("device_roles", "reserve_fan")), ("sensor", ("sensor_roles", "south_temperature"))):
        extra = copy.deepcopy(combined)
        row = extra
        for field in path:
            row = row[field]
        row["script"] = "synthetic-profile-secret"
        yield "schema2-script-" + name, encode(extra), 400, 400
    yield "schema1-zones", encode({**zoned, "schema_version": 1}), 400, 400
    north, south = zoned["zones"].values()
    for label, zones in (("null", None), ("empty", {}), ("unassigned", {"north": north}),
                         ("invalid-id", {"North": north, "south": south}),
                         ("shared-output", {"north": north, "south": {**south, "devices": ["exhaust_fan", "reserve_fan"]}}),
                         ("foreign-output", {"north": north, "south": {**south, "devices": ["absent"]}}),
                         ("foreign-sensor", {"north": north, "south": {**south, "sensors": ["absent"]}}),
                         ("cross-zone-rule", {"north": {**north, "sensors": []}, "south": south}),
                         ("duplicate-input", {"north": {**north, "sensors": ["air_temperature"] * 2}, "south": south}),
                         ("duplicate-member", {"north": north, "south": {**south, "devices": ["reserve_fan"] * 2}}),
                         ("extra", {"north": {**north, "priority": 1}, "south": south}),
                         ("wrong-type", {"north": north, "south": {**south, "sensors": None}}),
                         ("control-character", {"north": north, "south": {**south, "devices": ["reserve_fan\0other"]}})):
        yield "schema2-zone-" + label, encode({**zoned, "zones": zones}), 400, 400
    maximum_zones = copy.deepcopy(zoned)
    for i in range(5):
        role = f"fan_{i}"
        maximum_zones["device_roles"][role] = maximum_zones["device_roles"]["reserve_fan"]
        maximum_zones["zones"][f"bay-{i}"] = {"devices": [role], "sensors": []}
    yield "schema2-seven-zones", encode(maximum_zones), 200, 200
    maximum_zones["zones"]["overflow"] = south
    yield "schema2-eight-zones", encode(maximum_zones), 400, 400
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

    # Portable v1 rules read sensor roles. Devices cannot supply rule inputs.
    for name, sources in (("self-reference", ["exhaust_fan"]),
                          ("mutual-reference", ["second_fan", "exhaust_fan"])):
        profile = copy.deepcopy(seed)
        for device, source in zip(("exhaust_fan", "second_fan"), sources):
            profile["device_roles"][device] = dict(seed["device_roles"]["exhaust_fan"])
            settings = copy.deepcopy(seed["automation"]["exhaust_fan"])
            settings["rules"][0]["sensor_role"] = source
            profile["automation"][device] = settings
        yield name, encode(profile), 400, 400

    # Exercise the field allowlist at every declaration level.
    for section, path in (
        ("profile", ()), ("sensor", ("sensor_roles", "air_temperature")),
        ("device", ("device_roles", "exhaust_fan")),
        ("automation", ("automation", "exhaust_fan")),
        ("rule", ("automation", "exhaust_fan", "rules", 0)),
    ):
        profile = copy.deepcopy(seed)
        obj = profile
        for key in path:
            obj = obj[key]
        obj["wifi_password"] = "synthetic-profile-secret"
        yield f"credential-field-{section}", encode(profile), 400, 400

    unbound = copy.deepcopy(seed)
    unbound["sensor_roles"]["extra_input"] = {
        **reference, "required": False, "mqtt_password": "synthetic-profile-secret",
    }
    yield "credential-field-unbound", encode(unbound), 400, 400

    # Exercise each required field independently, including nested shape checks.
    for section, path in (
        ("sensor", ("sensor_roles", "air_temperature")),
        ("device", ("device_roles", "exhaust_fan")),
        ("rule", ("automation", "exhaust_fan", "rules", 0)),
    ):
        original = seed
        for key in path:
            original = original[key]
        for field in original:
            profile = copy.deepcopy(seed)
            obj = profile
            for key in path:
                obj = obj[key]
            del obj[field]
            yield f"missing-{section}-{field}", encode(profile), 400, 400

    # Fixed seed keeps serialization variants reproducible in both test runners.
    rng = random.Random(41004)
    for index in range(16):
        fields = list(seed.items())
        rng.shuffle(fields)
        profile = dict(fields)
        profile["description"] = rng.choice(['Quote: "', "Backslash: \\", "Grün", "Luft 🌱"])
        profile["safety_notes"] = ["First line\nSecond line", "Check before release."]
        data = json.dumps(profile, ensure_ascii=bool(index % 2),
                          indent=rng.choice([None, 1, 2])).encode("utf-8")
        yield f"serialization-{index}", data, 200, 200
        yield f"incomplete-{index}", data[:rng.randrange(1, len(data))], 400, 400
