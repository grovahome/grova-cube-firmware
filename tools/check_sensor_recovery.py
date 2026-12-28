"""Compare three saved local Founder status files during a paused sensor check."""
import argparse
import json
import math
from pathlib import Path
import re

from bench_identity import paired_identity, read_status
from check_ota import idle_counters
from firmware_image import pause_evidence
from record_redundancy import descriptor_identity
from record_soak import (FOUNDER_ANALOG_OUTPUT_IDS, I2C_SCAN_COUNTERS, UINT32_MAX, exact_zero_readings,
                         i2c_root_scan, reported_analog_setpoints, reports_all_outputs_off)

# Physical signals in devices.cpp use founderAutomation::InputMaxAgeMs.
FRESH_MS = 10000
SOURCE = re.compile(r"([A-Za-z0-9]+)@(root0|ch[0-7])/0x([0-7][0-9A-F])")
ADDRESSES = {"SHT4x": (0x44, 0x45), "SCD41": (0x62,), "AHT20": (0x38,), "BMP280": (0x76, 0x77),
             "BME280": (0x76, 0x77), "VEML7700": (0x10,), "LTR390": (0x53,), "VL53L0X": (0x29,)}
# Physical devices.cpp capabilities and signal_registry.cpp wire units.
PHYSICAL_SIGNALS = {
    "climate.temperature_c": ("C", ("SHT4x", "SCD41", "AHT20", "BMP280", "BME280")),
    "climate.humidity_pct": ("%", ("SHT4x", "SCD41", "AHT20", "BME280")),
    "climate.pressure_hpa": ("hPa", ("BMP280", "BME280")),
    "climate.co2_ppm": ("ppm", ("SCD41",)),
    "light.lux": ("lx", ("VEML7700",)),
    "light.uv_index": ("index", ("LTR390",)),
    "distance.mm": ("mm", ("VL53L0X",)),
}


def pause_counters(status):
    rest = status.get("rest_mode")
    if (not isinstance(rest, dict) or rest.get("enabled") is not True or len(pause_evidence(status)) != 3
            or not reports_all_outputs_off(status)
            or not exact_zero_readings(reported_analog_setpoints(status), FOUNDER_ANALOG_OUTPUT_IDS)):
        raise ValueError("Expected saved Pause, seven zero duties and two zero analog setpoints")
    return idle_counters(status, live=True)


def unconfirmed_slot(item):
    """Reserve the bus address of a detected chip until identification succeeds."""
    channel, address = item.get("channel"), item.get("address")
    kind, samples = item.get("type"), item.get("signals")
    if (type(channel) is not int or not -1 <= channel < 8 or type(address) is not int
            or not isinstance(kind, str) or address not in ADDRESSES.get(kind, ())
            or item.get("ready") is not False or item.get("valid") is not False
            or item.get("age_ms", False) is not None or not isinstance(samples, list)
            or any(not isinstance(s, dict) or s.get("quality") != "MISSING" or s.get("valid") is not False
                   or any(s.get(k, False) is not None for k in ("value", "age_ms", "sampled_at_ms"))
                   for s in samples)):
        raise ValueError("Conflicting evidence for an unconfirmed sensor")
    return channel, address


def physical_slot(name):
    match = SOURCE.fullmatch(name) if isinstance(name, str) else None
    if not match:
        raise ValueError("Malformed physical sensor source")
    kind, lane, address = match.groups()
    channel = -1 if lane == "root0" else int(lane[-1])
    return kind, (channel, int(address, 16))


def reading(status, source, signal):
    _, selected = physical_slot(source)
    devices = status.get("devices")
    if not isinstance(devices, list):
        raise ValueError("Missing local sensor inventory")
    target = None
    seen = set()
    for item in devices:
        name = item.get("source") if isinstance(item, dict) else None
        if name == "":
            key = unconfirmed_slot(item)
            if key == selected:
                raise ValueError("Selected sensor address is unconfirmed")
            if key in seen:
                raise ValueError("Ambiguous physical sensor address")
            seen.add(key)
            continue
        kind, key = physical_slot(name)
        if (key in seen or key[1] not in ADDRESSES.get(kind, ()) or item.get("type") != kind
                or type(item.get("channel")) is not int
                or type(item.get("address")) is not int or (item["channel"], item["address"]) != key):
            raise ValueError("Ambiguous or inconsistent physical sensor address")
        seen.add(key)
        if name == source:
            target = item
    if target is None:
        return "ABSENT", None
    signals = target.get("signals")
    if not isinstance(signals, list) or any(not isinstance(s, dict) for s in signals):
        raise ValueError("Missing sensor signals")
    matches = [s for s in signals if s.get("id") == signal]
    if len(matches) != 1:
        raise ValueError("Missing or ambiguous signal on the selected sensor")
    sample = matches[0]
    if signal not in PHYSICAL_SIGNALS or target["type"] not in PHYSICAL_SIGNALS[signal][1]:
        raise ValueError("Unsupported physical signal for the selected sensor")
    # Older captures may omit the unit. Never accept a conflicting label,
    # even on a missing or invalid reading without a numeric value.
    if "unit" in sample and sample["unit"] != PHYSICAL_SIGNALS[signal][0]:
        raise ValueError("Unexpected unit for the selected physical signal")
    age, stamp, value = (sample.get(k) for k in ("age_ms", "sampled_at_ms", "value"))
    quality = sample.get("quality")
    if not {"age_ms", "sampled_at_ms", "value"} <= sample.keys():
        raise ValueError("Incomplete signal evidence")
    if quality == "MISSING":
        if (sample.get("valid") is not False or target.get("valid") is not False
                or "age_ms" not in target or any(v is not None for v in (value, stamp, age, target["age_ms"]))):
            raise ValueError("Conflicting missing signal evidence")
        return quality, None
    if (type(age) is not int or not 0 <= age < UINT32_MAX or type(stamp) is not int or not 0 <= stamp <= UINT32_MAX
            or type(target.get("age_ms")) is not int or age != target["age_ms"]):
        raise ValueError("Invalid measurement time")
    # Only use unambiguous captures. A status assembled across a second
    # boundary can be sampled again, without inferring a new measurement.
    second = status["uptime_s"] * 1000
    offset = (stamp + age - second) & UINT32_MAX
    if offset >= 1000:
        raise ValueError("Sample and age do not resolve to the reported uptime second")
    # Use the non-wrapping uptime to put all three samples on one timeline.
    sampled = second + offset - age
    if sampled < 0:
        raise ValueError("Sample predates this boot")
    if quality == "OK":
        if (target.get("ready") is not True or target.get("valid") is not True or sample.get("valid") is not True
                or age >= FRESH_MS or type(value) not in (float, int) or not math.isfinite(value)):
            raise ValueError("Expected a fresh, valid observation")
        if target["type"] == "VL53L0X" and (not 30 <= value <= 2000 or value != int(value)):
            raise ValueError("Expected a VL53L0X result in whole millimetres from 30 to 2000")
    elif (quality not in ("STALE", "INVALID") or sample.get("valid") is not False or value is not None
          or (quality == "STALE" and target.get("valid") is not False)
          or (quality == "STALE") != (age >= FRESH_MS)):
        raise ValueError("Conflicting signal quality and sample age")
    return quality, sampled


def descriptor_sample(status, snapshot, source, signal):
    """Bind the serial to the exact fresh reading in a validated status."""
    fixture = {"cube_id": status["cube_id"], "policy": {"sources": [source]}}
    boot, identities = descriptor_identity(snapshot, fixture)
    if (boot != status["boot_session_id"] or type(snapshot.get("max_sample_age_ms")) is not int
            or snapshot["max_sample_age_ms"] != FRESH_MS):
        raise ValueError("Sensor descriptor boot or freshness limit differs")
    item = next(x for x in snapshot["items"] if x["source"] == source)
    rows = item.get("reference_readings")
    if not isinstance(rows, list) or any(not isinstance(row, dict) for row in rows):
        raise ValueError("Missing descriptor reference readings")
    references = [row for row in rows if row.get("signal") == signal]
    if len(references) != 1:
        raise ValueError("Missing or ambiguous descriptor signal")
    ref = references[0]
    device = next(x for x in status["devices"] if x["source"] == source)
    sample = next(x for x in device["signals"] if x.get("id") == signal)
    age = ref.get("age_ms")
    if (ref.get("quality") != "OK" or type(ref.get("raw_value")) not in (int, float)
            or ref["raw_value"] != sample["value"] or type(ref.get("sampled_at_ms")) is not int
            or ref["sampled_at_ms"] != sample["sampled_at_ms"] or type(age) is not int
            or not sample["age_ms"] <= age < FRESH_MS):
        raise ValueError("Descriptor must follow status and report the same fresh raw sample")
    return identities[source], age


def compare(before, lost, after, board, source, signal, *, descriptors=None, max_loss_to_sample_ms=None):
    if max_loss_to_sample_ms is not None and (
            type(max_loss_to_sample_ms) is not int or not 1 <= max_loss_to_sample_ms <= UINT32_MAX):
        raise ValueError(f"--max-loss-to-sample-ms must be an integer from 1 to {UINT32_MAX}")
    identity = paired_identity(before, after)
    paired_identity(before, lost)
    if (identity["cube_id"] != board or not {"hardware_profile", "firmware_build_env", "equipment_revision",
                                              "running_slot", "chip_revision"} <= identity.keys()):
        raise ValueError("Expected the commissioned Founder board, build, slot and revision")
    if not SOURCE.fullmatch(source) or not signal.strip():
        raise ValueError("Select one physical source and signal")
    samples = before, lost, after
    times = [s["uptime_s"] for s in samples]
    if not times[0] < times[1] < times[2]:
        raise ValueError("Need three ordered uptime seconds in the same boot")
    counters = pause_counters(before)
    if any(pause_counters(s) != counters for s in (lost, after)):
        raise ValueError("Output activity during paused sensor check")
    if any(not isinstance(s.get("i2c_root_scan"), dict) or not isinstance(s["i2c_root_scan"].get("mux_state"), str)
           for s in samples):
        raise ValueError("Missing I2C scan state")
    scans = [i2c_root_scan(s["i2c_root_scan"]) for s in samples]
    if any(not s or not s["completed_count"] or any(s[k] == UINT32_MAX for k in I2C_SCAN_COUNTERS) for s in scans):
        raise ValueError("Missing or saturated I2C scan evidence")
    if any(not scans[0][k] <= scans[1][k] <= scans[2][k] for k in I2C_SCAN_COUNTERS):
        raise ValueError("I2C scan counters regressed")
    if "@ch" in source and any(scans[i]["mux_state"] != "available" or samples[i].get("mux_present") is not True
                               for i in (0, 2)):
        raise ValueError("Expected the selected mux lane before and after loss")
    first, fault, last = [reading(s, source, signal) for s in samples]
    if first[0] != "OK" or fault[0] == "OK" or last[0] != "OK":
        raise ValueError("Expected a valid signal, its loss and a valid signal again")
    if fault[1] is not None and fault[1] < first[1]:
        raise ValueError("Loss sample predates the previous measurement on this source")
    # Exclude the whole loss second and retain the single-cycle capture limit.
    loss_second_ms = times[1] * 1000
    elapsed = (times[2] - times[1]) * 1000
    if elapsed + 1000 > UINT32_MAX or last[1] < loss_second_ms + 1000:
        raise ValueError("Recovery sample must demonstrably follow the loss")
    if descriptors is not None:
        previous, current = descriptors
        original, age = descriptor_sample(before, previous, source, signal)
        recovered, _ = descriptor_sample(after, current, source, signal)
        if first[1] + age >= loss_second_ms:
            raise ValueError("First descriptor must precede the loss second")
        if original != recovered:
            raise ValueError("Sensor serial or replacement counter changed")
        identity["serial_identity_matched"] = True
    if max_loss_to_sample_ms is not None:
        # A loss snapshot gives its uptime second, not the physical disconnect
        # or reconnect time. Use every possible millisecond in that second.
        upper = last[1] - loss_second_ms
        lower = upper - 999
        if upper > max_loss_to_sample_ms:
            verdict = "Exceeded" if lower > max_loss_to_sample_ms else "Cannot confirm"
            raise ValueError(f"Loss snapshot to recovered sample spans {lower}..{upper} ms. "
                             f"{verdict} the {max_loss_to_sample_ms} ms limit")
        identity["loss_to_sample_ms"] = {"min": lower, "max": upper, "limit": max_loss_to_sample_ms}
    return {**identity, "uptime_s": times, "source": source, "signal": signal, "loss": fault[0],
            "recovered_sample_ms": last[1] & UINT32_MAX, "idle_counters_unchanged": True, "i2c_root_scan": scans}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("before", "lost", "after"):
        parser.add_argument(name, type=Path)
    for option in ("--board-id", "--source", "--signal"):
        parser.add_argument(option, required=True)
    parser.add_argument("--descriptors", type=Path, nargs=2, metavar=("BEFORE", "AFTER"),
                        help="Match two saved SHT4x or SCD41 descriptors to their status samples")
    parser.add_argument("--max-loss-to-sample-ms", type=int, metavar="N",
                        help="Require at most N ms from the start of the loss snapshot's uptime second "
                             "to the recovered sample. Physical reconnect time is unknown.")
    args = parser.parse_args()
    try:
        files = (args.before, args.lost, args.after)
        descriptors = tuple(map(read_status, args.descriptors)) if args.descriptors else None
        report = compare(*map(read_status, files), args.board_id, args.source, args.signal,
                         descriptors=descriptors, max_loss_to_sample_ms=args.max_loss_to_sample_ms)
    except (ValueError, OSError, OverflowError) as error:
        parser.error(str(error))
    print(json.dumps(report, indent=2))


if __name__ == "__main__":
    main()
