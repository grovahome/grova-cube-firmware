"""Observe an explicit Founder physical sensor policy and replay its transitions."""

import argparse
from datetime import datetime, timezone
from http.client import HTTPException
import json
import math
import re
from pathlib import Path
import sys
import time

from check_ota import REDUNDANCY_PREVIEW_PATH, SENSOR_DESCRIPTORS_PATH, get_status, request_json
from founder_sensor_contract import check_policy_timing
from record_soak import BOOT_SESSION_HEX, UINT32_MAX, parse_controller_json


def finite(value):
    return type(value) in (int, float) and -sys.float_info.max <= value <= sys.float_info.max


def validate_fixture(fixture):
    if not isinstance(fixture, dict) or fixture.get("format") not in ("grova-redundancy-v1", "grova-running-rule-v1"):
        raise ValueError("Expected a redundancy fixture header")
    if not isinstance(fixture.get("cube_id"), str) or not fixture["cube_id"].strip():
        raise ValueError("Board ID required")
    if fixture["format"] == "grova-running-rule-v1":
        target = fixture.get("rule")
        if (not isinstance(target, dict) or target.get("slot") not in ("FAN1", "FAN2", "dev1", "dev2", "dev3", "dev4", "dev5")
                or type(target.get("priority")) is not int or not 1 <= target["priority"] <= 6
                or type(target.get("revision")) is not int or not 0 <= target["revision"] <= UINT32_MAX):
            raise ValueError("Running rule requires a slot, priority and pinned equipment revision")
    elif "rule" in fixture:
        raise ValueError("Unexpected rule target in preview capture")
    if "record_serials" in fixture and type(fixture["record_serials"]) is not bool:
        raise ValueError("Invalid serial recording flag")
    policy = fixture.get("policy")
    if not isinstance(policy, dict) or set(policy) != {"signal", "sources", "quorum", "max_spread"}:
        raise ValueError("Expected a complete policy")
    if type(fixture.get("planned_samples")) is not int or fixture["planned_samples"] < 1:
        raise ValueError("Expected a positive planned sample count")
    sources = policy["sources"]
    if (not isinstance(sources, list) or not 2 <= len(sources) <= 8 or
            not all(isinstance(s, str) and s and len(s) < 40 for s in sources) or len(set(sources)) != len(sources)):
        raise ValueError("Expected two to eight distinct ordered source IDs")
    if (not isinstance(policy["signal"], str) or not policy["signal"] or
            type(policy["quorum"]) is not int or not 1 <= policy["quorum"] <= len(sources) or
            not finite(policy["max_spread"]) or policy["max_spread"] < 0):
        raise ValueError("Invalid quantity, quorum or spread")
    if not finite(fixture.get("interval_s")) or fixture["interval_s"] <= 0:
        raise ValueError("Expected a positive interval")


def descriptor_identity(snapshot, fixture):
    if isinstance(snapshot, dict) and isinstance(snapshot.get("error"), str):
        raise ValueError("Descriptor capture failed: " + snapshot["error"])
    if (not isinstance(snapshot, dict) or snapshot.get("cube_id") != fixture["cube_id"] or
            type(snapshot.get("version")) is not int or snapshot["version"] != 1 or
            not isinstance(snapshot.get("boot_session_id"), str) or not BOOT_SESSION_HEX.fullmatch(snapshot["boot_session_id"]) or
            not isinstance(snapshot.get("items"), list)):
        raise ValueError("Sensor descriptor identity unavailable")
    identities = {}
    sources = fixture["policy"]["sources"]
    for item in snapshot["items"]:
        if not isinstance(item, dict) or not isinstance(item.get("source"), str):
            raise ValueError("Malformed sensor descriptor")
        source = item["source"]
        if source not in sources:
            continue
        digits = {"SHT4x": 8, "SCD41": 12}.get(source.partition("@")[0])
        serial, replacements = item.get("serial_hex"), item.get("replacements_since_boot")
        if (source in identities or not digits or not isinstance(serial, str) or
                not re.fullmatch(r"[0-9A-Fa-f]{%d}" % digits, serial) or type(replacements) is not int or
                not 0 <= replacements < 0xffffffff):
            raise ValueError(f"Invalid or ambiguous sensor identity for {source}")
        identities[source] = (serial.upper(), replacements)
    if any(source not in identities for source in sources):
        raise ValueError("A selected sensor has no detected serial")
    if len({(source.partition("@")[0], value[0]) for source, value in identities.items()}) != len(identities):
        raise ValueError("The same sensor serial appears at multiple selected sources")
    return snapshot["boot_session_id"], identities


def read_descriptors(origin, fixture):
    try:
        payload = request_json(origin, SENSOR_DESCRIPTORS_PATH, 24 * 1024)
        boot, identities = descriptor_identity(payload, fixture)
        return {"version": 1, "cube_id": fixture["cube_id"], "boot_session_id": boot,
                "items": [{"source": source, "serial_hex": serial, "replacements_since_boot": count}
                          for source, (serial, count) in identities.items()]}
    except (ValueError, OSError, HTTPException) as error:
        return {"error": str(error) or type(error).__name__}


def decision(reply, fixture):
    policy = fixture["policy"]
    if (not isinstance(reply, dict) or reply.get("cube_id") != fixture["cube_id"] or
            not isinstance(reply.get("boot_session_id"), str) or not BOOT_SESSION_HEX.fullmatch(reply["boot_session_id"]) or
            reply.get("signal") != policy["signal"] or type(reply.get("quorum")) is not int or reply["quorum"] != policy["quorum"]):
        raise ValueError("Preview fixture identity or quorum mismatch")
    rows = reply.get("observations")
    if (not isinstance(rows, list) or not all(isinstance(row, dict) for row in rows) or
            [row.get("source") for row in rows] != policy["sources"]):
        raise ValueError("Preview source order mismatch")
    valid = []
    for row in rows:
        if row.get("quality") not in ("MISSING", "INVALID", "STALE", "OK"):
            raise ValueError("Missing source quality")
        if "timing" in row or "age_upper_bound_ms" in row:
            bound = row.get("age_upper_bound_ms")
            if (row.get("timing") != "unknown_sample_time" or "age_ms" in row or "value" in row or
                    ("age_upper_bound_ms" in row and (type(bound) is not int or not 0 <= bound < 0xffffffff))):
                raise ValueError("Inconsistent source timing evidence")
            continue
        if row["quality"] == "OK":
            if not finite(row.get("value")) or type(row.get("age_ms")) is not int or not 0 <= row["age_ms"] < 10000:
                raise ValueError("Invalid fresh observation")
            valid.append(row)
    if type(reply.get("valid_sources")) is not int or reply["valid_sources"] != len(valid):
        raise ValueError("Invalid source count")
    if "max_sample_skew_ms" in reply and (type(reply["max_sample_skew_ms"]) is not int or reply["max_sample_skew_ms"] != 2000):
        raise ValueError("Unexpected sample skew limit")
    ages = [row["age_ms"] for row in valid]
    skew = max(ages) - min(ages) if ages else None
    if "spread" in reply:
        values = [row["value"] for row in valid]
        spread = reply["spread"]
        if not values or not finite(spread) or spread < 0:
            raise ValueError("Invalid measured spread")
        low, high = min(values), max(values)
        # The observations are serialized floats (six decimal places near one).
        # Subtracting rounded observations can lose precision near equal readings.
        rounding = max(1, abs(low), abs(high), spread) * 1.5e-6 if len(values) > 1 else 0
        if abs((high - low) - spread) > rounding:
            raise ValueError("Reported spread differs from observed source values")
    if "sample_skew_ms" in reply and (type(reply["sample_skew_ms"]) is not int or reply["sample_skew_ms"] != skew):
        raise ValueError("Reported sample skew differs from observed source ages")
    state = reply.get("state")
    selected = None
    if len(valid) < policy["quorum"]:
        expected = "below_quorum"
    elif skew > 2000:
        expected = "sample_skew"
    else:
        if not finite(reply.get("spread")) or reply["spread"] < 0:
            raise ValueError("Missing measured spread")
        # The controller compares its original floats before rounding them for JSON.
        spread, limit = reply["spread"], policy["max_spread"]
        if not math.isclose(spread, limit, rel_tol=1e-8, abs_tol=1e-12) and (state == "disagreement") != (spread > limit):
            raise ValueError("Decision inconsistent with measured spread")
        if state == "disagreement":
            expected = state
        else:
            selected = valid[0]["source"]
            expected = "primary" if selected == policy["sources"][0] else "fallback"
    if state != expected or reply.get("selected_source") != selected:
        raise ValueError("Decision inconsistent with observations")
    if selected is None:
        if reply.get("value") is not None:
            raise ValueError("Unexpected selected value without a source")
    elif not finite(reply.get("value")) or reply["value"] != valid[0]["value"]:
        raise ValueError("Selected value differs from the selected source observation")
    return reply["boot_session_id"], state, selected, skew if len(valid) >= 2 else None


def running_evidence(status, fixture):
    target = fixture["rule"]
    if not isinstance(status, dict) or not isinstance(status.get("rest_mode"), dict):
        raise ValueError("Running status unavailable")
    slot = target["slot"]
    if slot.startswith("FAN"):
        fans = status.get("fan_ports")
        device = fans[int(slot[-1]) - 1] if isinstance(fans, list) and len(fans) == 2 else None
        if not isinstance(device, dict) or device.get("enabled") is not True:
            raise ValueError("Configured fan is unavailable")
    else:
        equipment = status.get("equipment")
        devices = [d for d in equipment if isinstance(d, dict) and d.get("id") == slot] if isinstance(equipment, list) else []
        device = devices[0] if len(devices) == 1 else None
    if not isinstance(device, dict) or device.get("mode") != "automatic" or status["rest_mode"].get("enabled") is not False:
        raise ValueError("Rule is not running automatically")
    config, decision = device.get("automation"), device.get("automation_status")
    index = target["priority"] - 1
    def rule_at(section):
        rules = section.get("rules") if isinstance(section, dict) else None
        if not isinstance(rules, list) or index >= len(rules) or not isinstance(rules[index], dict):
            raise ValueError("Expected assigned rule at the selected priority")
        return rules[index]
    rule, sample = rule_at(config), rule_at(decision)
    evidence = {"cube_id": status.get("cube_id"), "boot_session_id": status.get("boot_session_id"),
                "revision": status.get("equipment_revision"), "slot": slot, "priority": sample.get("priority"),
                "policy": rule.get("source_policy"), "source": sample.get("source"), "signal": sample.get("signal"),
                "execution_block": decision.get("execution_block"), "evaluated_at_ms": decision.get("evaluated_at_ms"),
                "evaluated_age_ms": decision.get("evaluated_age_ms"), "primary_quality": sample.get("primary_quality"),
                "selection_reason": sample.get("selection_reason"), "selected_source": sample.get("selected_source")}
    if "selected_source" not in sample or rule.get("source") != evidence["source"] or rule.get("signal") != evidence["signal"]:
        raise ValueError("Missing or inconsistent rule diagnostics")
    if "selected" in sample or "winning_rule" in decision:
        evidence["arbitration"] = {"selected": sample.get("selected"), "winning_rule": decision.get("winning_rule"),
                                   "requested_percent": sample.get("requested_percent"),
                                   "demand_percent": decision.get("demand_percent")}
    running_decision(evidence, fixture)
    return evidence


def running_decision(row, fixture):
    target, policy = fixture["rule"], fixture["policy"]
    if (not isinstance(row, dict) or row.get("cube_id") != fixture["cube_id"]
            or not isinstance(row.get("boot_session_id"), str) or not BOOT_SESSION_HEX.fullmatch(row["boot_session_id"])
            or row.get("slot") != target["slot"] or type(row.get("priority")) is not int or row["priority"] != target["priority"]
            or type(row.get("revision")) is not int or row["revision"] != target["revision"]
            or row.get("source") != policy["sources"][0] or row.get("signal") != policy["signal"]
            or row.get("policy") != policy or type(row["policy"]["quorum"]) is not int or not finite(row["policy"]["max_spread"])):
        raise ValueError("Running rule identity or assigned policy changed")
    if (row.get("execution_block") != "NONE" or type(row.get("evaluated_at_ms")) is not int
            or not 0 <= row["evaluated_at_ms"] <= UINT32_MAX or type(row.get("evaluated_age_ms")) is not int
            or not 0 <= row["evaluated_age_ms"] < min(10000, 2000 * fixture["interval_s"])):
        raise ValueError("Blocked, absent or stale rule evaluation")
    state, selected, quality = row.get("selection_reason"), row.get("selected_source"), row.get("primary_quality")
    if ("selected_source" not in row or quality not in ("OK", "MISSING", "INVALID", "STALE", "unknown_sample_time")
            or state not in ("primary", "fallback", "below_quorum", "sample_skew", "disagreement")
            or (state == "primary" and (selected != policy["sources"][0] or quality != "OK"))
            or (state == "fallback" and (selected not in policy["sources"][1:] or quality == "OK"))
            or (state not in ("primary", "fallback") and selected is not None)):
        raise ValueError("Inconsistent running source selection")
    if "arbitration" in row:
        arb = row["arbitration"]
        if not isinstance(arb, dict) or set(arb) != {"selected", "winning_rule", "requested_percent", "demand_percent"}:
            raise ValueError("Incomplete rule arbitration evidence")
        winner, request, demand = arb["winning_rule"], arb["requested_percent"], arb["demand_percent"]
        if (type(winner) is not int or not -1 <= winner < 6 or type(demand) is not int or not 0 <= demand <= 100
                or (request is not None and (type(request) is not int or not 0 <= request <= 100))
                or arb["selected"] is not (request is not None and winner == row["priority"] - 1)
                or (arb["selected"] and state not in ("primary", "fallback"))):
            raise ValueError("Inconsistent rule arbitration evidence")
    return row["boot_session_id"], state, selected, None


def replay(lines):
    fixture = parse_controller_json(next(lines, ""))
    validate_fixture(fixture)
    report = {"fixture": fixture, "observations": 0, "unavailable": 0, "states": {}, "events": []}
    report["fresh_source_skew_ms_by_state"] = {}
    report["fallback_skips_by_source"] = {}
    running = fixture["format"] == "grova-running-rule-v1"
    cycle_start = None
    report["failover_recoveries"] = []
    previous = last_boot = previous_tick = previous_selected = None
    endpoints = {}
    observed_boots = set()
    previous_time = -1
    previous_end = -1
    for line in lines:
        row = parse_controller_json(line)
        if not isinstance(row, dict) or type(row.get("sequence")) is not int or row["sequence"] != report["observations"] + 1:
            raise ValueError("Observation sequence discontinuity")
        if fixture.get("record_serials") is True:
            for field, sequence in (("before", 1), ("after", fixture["planned_samples"])):
                if row["sequence"] == sequence:
                    endpoints[field] = row.get("descriptors_" + field)
        elapsed = row.get("elapsed_s")
        if not finite(elapsed) or elapsed < 0 or elapsed < previous_end:
            raise ValueError("Invalid observation time")
        end = row.get("request_end_elapsed_s", elapsed)
        if not finite(end) or end < elapsed:
            raise ValueError("Invalid observation completion time")
        previous_end = end
        prior_elapsed = previous_time
        previous_time = elapsed
        report["observations"] += 1
        event = {"sequence": row["sequence"], "elapsed_s": elapsed}
        if "request_end_elapsed_s" in row:
            event["request_end_elapsed_s"] = end
        if prior_elapsed >= 0 and end - prior_elapsed > 2 * fixture["interval_s"]:
            kind = ("sampling_gap" if elapsed - prior_elapsed > 2 * fixture["interval_s"]
                    else "observation_timing_uncertain")
            report["events"].append(dict(event, kind=kind))
            previous = cycle_start = None
        if "error" in row:
            if not isinstance(row["error"], str) or not row["error"] or "preview" in row or "rule" in row:
                raise ValueError("Invalid error record")
            report["unavailable"] += 1
            report["events"].append(dict(event, kind="unavailable", error=row["error"]))
            previous = cycle_start = None
            continue
        if running:
            boot, state, source, skew = running_decision(row.get("rule"), fixture)
            event.update(primary_quality=row["rule"]["primary_quality"], evaluated_at_ms=row["rule"]["evaluated_at_ms"])
            arbitration = row["rule"].get("arbitration", {})
            if arbitration:
                event["arbitration"] = arbitration
        else:
            boot, state, source, skew = decision(row.get("preview"), fixture)
        if state == "fallback" and not running:
            for observation in row["preview"]["observations"]:
                if observation["source"] == source:
                    break
                reasons = report["fallback_skips_by_source"].setdefault(observation["source"], {})
                reason = observation.get("timing", observation["quality"])
                reasons[reason] = reasons.get(reason, 0) + 1
        if skew is not None:
            group = report["fresh_source_skew_ms_by_state"].setdefault(state, {"count": 0, "min": skew, "max": skew})
            group["count"] += 1
            group["min"] = min(group["min"], skew)
            group["max"] = max(group["max"], skew)
        observed_boots.add(boot)
        event.update(boot_session_id=boot, state=state, selected_source=source)
        if last_boot is not None and boot != last_boot:
            report["events"].append(dict(event, kind="boot_changed", previous_boot=last_boot))
            previous = cycle_start = None
        if running and previous is not None:
            delta = (event["evaluated_at_ms"] - previous_tick) & UINT32_MAX
            if delta >= 2**31 or (delta == 0 and previous != (state, source)):
                report["events"].append(dict(event, kind="evaluation_order_uncertain",
                                             previous_evaluated_at_ms=previous_tick))
                previous = cycle_start = None
        if previous is None:
            report["events"].append(dict(event, kind="baseline"))
        elif previous != (state, source):
            report["events"].append(dict(event, kind="transition", previous_state=previous[0], previous_source=previous[1]))
        if previous and previous[0] == "primary" and state == "fallback":
            cycle_start = {"boot_session_id": boot, "fallback_sequence": row["sequence"],
                           "last_primary_elapsed_s": prior_elapsed, "first_fallback_elapsed_s": elapsed}
            if running:
                cycle_start["fallback_evaluation_window_ms"] = [previous_tick, event["evaluated_at_ms"]]
                cycle_start["selected_at_every_observation"] = previous_selected is True
            if "request_end_elapsed_s" in row:
                cycle_start["first_fallback_request_end_s"] = end
        if running and cycle_start is not None and arbitration.get("selected") is not True:
            cycle_start["selected_at_every_observation"] = False
        if cycle_start is not None and state == "primary":
            cycle = {**cycle_start, "recovery_sequence": row["sequence"],
                     "last_fallback_elapsed_s": prior_elapsed, "recovery_elapsed_s": elapsed}
            if running:
                cycle["recovery_evaluation_window_ms"] = [previous_tick, event["evaluated_at_ms"]]
            if "request_end_elapsed_s" in row:
                cycle["recovery_request_end_s"] = end
            report["failover_recoveries"].append(cycle)
        if state != "fallback":
            cycle_start = None
        previous, last_boot = (state, source), boot
        if running:
            previous_tick = event["evaluated_at_ms"]
            previous_selected = arbitration.get("selected")
        report["states"][state] = report["states"].get(state, 0) + 1
    if not report["observations"]:
        raise ValueError("No observations recorded")
    if report["observations"] > fixture["planned_samples"]:
        raise ValueError("Observation count exceeds fixture plan")
    report["complete"] = report["observations"] == fixture["planned_samples"]
    if fixture.get("record_serials") is True:
        try:
            before_boot, before = descriptor_identity(endpoints.get("before"), fixture)
            after_boot, after = descriptor_identity(endpoints.get("after"), fixture)
            if {before_boot, after_boot} != observed_boots or len(observed_boots) != 1:
                raise ValueError("Different or unobserved boot across sensor inventories")
            sources = [{"source": source, "before_serial": before[source][0], "after_serial": after[source][0],
                        "before_replacements": before[source][1], "after_replacements": after[source][1]}
                       for source in fixture["policy"]["sources"]]
            report["serial_check"] = {"stable": before == after, "boot_session_id": before_boot, "sources": sources}
        except ValueError as error:
            report["serial_check"] = {"stable": False, "reason": str(error)}
    return report


def record(args, fixture):
    validate_fixture(fixture)
    check_policy_timing(fixture["policy"])
    with args.output.open("x", encoding="utf-8") as stream:
        def emit(row):
            print(json.dumps(row, allow_nan=False), file=stream, flush=True)

        emit(fixture)
        started = time.monotonic()
        for index in range(fixture["planned_samples"]):
            first_inventory = read_descriptors(args.origin, fixture) if index == 0 and fixture.get("record_serials") else None
            sampled = time.monotonic()
            row = {"sequence": index + 1, "elapsed_s": round(sampled - started, 6)}
            try:
                if fixture["format"] == "grova-running-rule-v1":
                    row["rule"] = running_evidence(get_status(args.origin), fixture)
                else:
                    preview = request_json(args.origin, REDUNDANCY_PREVIEW_PATH, 2048, preview=fixture["policy"])
                    decision(preview, fixture)
                    row["preview"] = preview
            except (ValueError, OSError, HTTPException) as error:
                row["error"] = str(error) or type(error).__name__
            row["request_end_elapsed_s"] = round(time.monotonic() - started, 6)
            if first_inventory is not None:
                row["descriptors_before"] = first_inventory
            if index + 1 == fixture["planned_samples"] and fixture.get("record_serials"):
                row["descriptors_after"] = read_descriptors(args.origin, fixture)
            emit(row)
            if index + 1 < fixture["planned_samples"]:
                time.sleep(max(0, sampled + fixture["interval_s"] - time.monotonic()))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    modes = parser.add_subparsers(dest="mode", required=True)
    capture = modes.add_parser("record")
    capture.add_argument("origin")
    capture.add_argument("--board-id", required=True)
    capture.add_argument("--signal", required=True)
    capture.add_argument("--source", action="append", required=True)
    capture.add_argument("--quorum", type=int, required=True)
    capture.add_argument("--max-spread", type=float, required=True)
    capture.add_argument("--interval", type=float, default=5, metavar="SECONDS")
    capture.add_argument("--rule-slot", choices=("dev1", "dev2", "dev3", "dev4", "dev5", "FAN1", "FAN2"),
                         help="Read the last evaluation of an assigned running rule from local status")
    capture.add_argument("--rule-priority", type=int)
    capture.add_argument("--equipment-revision", type=int)
    capture.add_argument("--record-serials", action="store_true",
                         help="Read sensor descriptors before the first preview and after the last preview")
    capture.add_argument("--samples", type=int, required=True)
    capture.add_argument("--output", type=Path, required=True)
    offline = modes.add_parser("report")
    offline.add_argument("path", type=Path)
    offline.add_argument("--require-stable-serials", action="store_true",
                         help="Require matching endpoint serials and replacement counters in the observed boot")
    offline.add_argument("--require-recovery", action="store_true",
                         help="Require a completed capture with an observed primary/fallback/primary cycle")
    offline.add_argument("--require-selected-recovery", action="store_true",
                         help="Require a completed recovery with the pinned rule selected at every observed decision")
    args = parser.parse_args()
    if args.mode == "record":
        fixture = {"format": "grova-redundancy-v1", "cube_id": args.board_id, "interval_s": args.interval,
                   "planned_samples": args.samples, "started_utc": datetime.now(timezone.utc).isoformat(),
                   "policy": {"signal": args.signal, "sources": args.source, "quorum": args.quorum,
                              "max_spread": args.max_spread}}
        if any(value is not None for value in (args.rule_slot, args.rule_priority, args.equipment_revision)):
            fixture.update(format="grova-running-rule-v1", rule={"slot": args.rule_slot, "priority": args.rule_priority,
                                                                 "revision": args.equipment_revision})
        if args.record_serials:
            fixture["record_serials"] = True
        record(args, fixture)
    else:
        with args.path.open(encoding="utf-8") as stream:
            report = replay(iter(stream))
        print(json.dumps(report, indent=2))
        if args.require_stable_serials and not report.get("serial_check", {}).get("stable"):
            sys.exit("Stable endpoint sensor identities required")
        if args.require_selected_recovery and not (report["complete"] and any(
                cycle.get("selected_at_every_observation") for cycle in report["failover_recoveries"])):
            sys.exit("Complete recovery with the pinned rule selected throughout the observations required")
        if args.require_recovery and not (report["complete"] and report["failover_recoveries"]):
            sys.exit("Complete capture with contiguous failover and recovery required")


if __name__ == "__main__":
    try:
        main()
    except (ValueError, OSError) as error:
        sys.exit(str(error))

