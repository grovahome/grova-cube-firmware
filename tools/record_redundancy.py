"""Observe an explicit Founder physical sensor policy and replay its transitions."""

import argparse
from datetime import datetime, timezone
from http.client import HTTPException
import json
import math
from pathlib import Path
import sys
import time

from check_ota import REDUNDANCY_PREVIEW_PATH, request_json
from record_soak import BOOT_SESSION_HEX, parse_controller_json


def finite(value):
    return type(value) in (int, float) and -sys.float_info.max <= value <= sys.float_info.max


def validate_fixture(fixture):
    if not isinstance(fixture, dict) or fixture.get("format") != "grova-redundancy-v1":
        raise ValueError("Expected a redundancy fixture header")
    if not isinstance(fixture.get("cube_id"), str) or not fixture["cube_id"].strip():
        raise ValueError("Board ID required")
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
        if row["quality"] == "OK":
            if not finite(row.get("value")) or type(row.get("age_ms")) is not int or not 0 <= row["age_ms"] < 10000:
                raise ValueError("Invalid fresh observation")
            valid.append(row)
    if type(reply.get("valid_sources")) is not int or reply["valid_sources"] != len(valid):
        raise ValueError("Invalid source count")
    state = reply.get("state")
    selected = None
    if len(valid) < policy["quorum"]:
        expected = "below_quorum"
    elif max(row["age_ms"] for row in valid) - min(row["age_ms"] for row in valid) > 2000:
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
    if state != expected or reply.get("selected_source") != selected or (selected and not finite(reply.get("value"))):
        raise ValueError("Decision inconsistent with observations")
    return reply["boot_session_id"], state, selected


def replay(lines):
    fixture = parse_controller_json(next(lines, ""))
    validate_fixture(fixture)
    report = {"fixture": fixture, "observations": 0, "unavailable": 0, "states": {}, "events": []}
    cycle_start = None
    report["failover_recoveries"] = []
    previous = last_boot = None
    previous_time = -1
    for line in lines:
        row = parse_controller_json(line)
        if not isinstance(row, dict) or type(row.get("sequence")) is not int or row["sequence"] != report["observations"] + 1:
            raise ValueError("Observation sequence discontinuity")
        elapsed = row.get("elapsed_s")
        if not finite(elapsed) or elapsed < 0 or elapsed < previous_time:
            raise ValueError("Invalid observation time")
        gap = previous_time >= 0 and elapsed - previous_time > 2 * fixture["interval_s"]
        previous_time = elapsed
        report["observations"] += 1
        event = {"sequence": row["sequence"], "elapsed_s": elapsed}
        if gap:
            report["events"].append(dict(event, kind="sampling_gap"))
            previous = cycle_start = None
        if "error" in row:
            if not isinstance(row["error"], str) or not row["error"] or "preview" in row:
                raise ValueError("Invalid error record")
            report["unavailable"] += 1
            report["events"].append(dict(event, kind="unavailable", error=row["error"]))
            previous = cycle_start = None
            continue
        boot, state, source = decision(row.get("preview"), fixture)
        event.update(boot_session_id=boot, state=state, selected_source=source)
        if last_boot is not None and boot != last_boot:
            report["events"].append(dict(event, kind="boot_changed", previous_boot=last_boot))
            previous = cycle_start = None
        if previous is None:
            report["events"].append(dict(event, kind="baseline"))
        elif previous != (state, source):
            report["events"].append(dict(event, kind="transition", previous_state=previous[0], previous_source=previous[1]))
        if previous and previous[0] == "primary" and state == "fallback":
            cycle_start = row["sequence"]
        if cycle_start is not None and state == "primary":
            report["failover_recoveries"].append({"boot_session_id": boot, "fallback_sequence": cycle_start,
                                                  "recovery_sequence": row["sequence"]})
        if state != "fallback":
            cycle_start = None
        previous, last_boot = (state, source), boot
        report["states"][state] = report["states"].get(state, 0) + 1
    if not report["observations"]:
        raise ValueError("No observations recorded")
    if report["observations"] > fixture["planned_samples"]:
        raise ValueError("Observation count exceeds fixture plan")
    report["complete"] = report["observations"] == fixture["planned_samples"]
    return report


def record(args, fixture):
    validate_fixture(fixture)
    with args.output.open("x", encoding="utf-8") as stream:
        def emit(row):
            print(json.dumps(row, allow_nan=False), file=stream, flush=True)

        emit(fixture)
        started = time.monotonic()
        for index in range(fixture["planned_samples"]):
            sampled = time.monotonic()
            row = {"sequence": index + 1, "elapsed_s": round(sampled - started, 6)}
            try:
                preview = request_json(args.origin, REDUNDANCY_PREVIEW_PATH, 2048, preview=fixture["policy"])
                decision(preview, fixture)
                row["preview"] = preview
            except (ValueError, OSError, HTTPException) as error:
                row["error"] = str(error) or type(error).__name__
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
    capture.add_argument("--samples", type=int, required=True)
    capture.add_argument("--output", type=Path, required=True)
    offline = modes.add_parser("report")
    offline.add_argument("path", type=Path)
    offline.add_argument("--require-recovery", action="store_true",
                         help="Require a completed capture with an observed primary/fallback/primary cycle")
    args = parser.parse_args()
    if args.mode == "record":
        fixture = {"format": "grova-redundancy-v1", "cube_id": args.board_id, "interval_s": args.interval,
                   "planned_samples": args.samples, "started_utc": datetime.now(timezone.utc).isoformat(),
                   "policy": {"signal": args.signal, "sources": args.source, "quorum": args.quorum,
                              "max_spread": args.max_spread}}
        record(args, fixture)
    else:
        with args.path.open(encoding="utf-8") as stream:
            report = replay(iter(stream))
        print(json.dumps(report, indent=2))
        if args.require_recovery and not (report["complete"] and report["failover_recoveries"]):
            sys.exit("Complete capture with contiguous failover and recovery required")


if __name__ == "__main__":
    try:
        main()
    except (ValueError, OSError) as error:
        sys.exit(str(error))

