"""Evaluate saved Founder analog meter readings against a supplied voltage tolerance."""

import argparse
import csv
from decimal import Decimal, InvalidOperation
import json
from pathlib import Path

from bench_identity import paired_identity, read_status
from firmware_image import pause_evidence
from record_soak import (FOUNDER_ANALOG_OUTPUT_IDS, exact_zero_readings,
                         reported_analog_setpoints, reports_all_outputs_off)


# Keep the first and last measurements distinct. The original worksheet
# has no 1 V column. Include that extra point in the verdict when measured.
STEPS = {"start_zero": 0, "1": 1, "2.5": 2.5, "5": 5, "7.5": 7.5, "10": 10, "return_zero": 0}
ORDER = {step: n for n, step in enumerate(STEPS)}
REQUIRED = tuple(step for step in STEPS if step != "1")


def volts(text):
    try:
        value = Decimal(text)
    except (InvalidOperation, TypeError, ValueError) as error:
        raise ValueError("Expected a decimal voltage") from error
    # The fixed-point calculations below must fit in the decimal context.
    if not value.is_finite() or value.copy_abs() > 10**12 or value.as_tuple().exponent < -12:
        raise ValueError("Expected a finite voltage with at most 12 fractional digits")
    return value


def evaluate(stream, tolerance_v, uncertainty_v="0"):
    tolerance = volts(tolerance_v)
    uncertainty = volts(uncertainty_v)
    if min(tolerance, uncertainty) < 0:
        raise ValueError("Tolerance and uncertainty must be nonnegative")
    reader = csv.reader(stream, strict=True)
    if next(reader, None) != ["port", "step", "measured_v"]:
        raise ValueError("Expected CSV columns port,step,measured_v")
    readings = {port: {} for port in sorted(FOUNDER_ANALOG_OUTPUT_IDS)}
    for row in reader:
        if len(row) != 3 or row[0] not in readings or row[1] not in STEPS:
            raise ValueError(f"Invalid worksheet row at line {reader.line_num}")
        port, step, raw = row
        points = readings[port]
        if points and ORDER[step] <= ORDER[next(reversed(points))]:
            raise ValueError(f"Repeated or out-of-order step at line {reader.line_num}")
        points[step] = volts(raw) if raw.strip() else None

    outputs = {}
    for port, points in readings.items():
        missing = [key for key in REQUIRED if points.get(key) is None]
        errors = {key: abs(value - Decimal(str(STEPS[key]))) for key, value in points.items() if value is not None}
        peak = max(errors.values(), default=None)
        verdict = "INCONCLUSIVE"
        if peak is not None and peak - uncertainty > tolerance:
            verdict = "FAIL"
        elif not missing and peak + uncertainty <= tolerance:
            verdict = "PASS"
        outputs[port] = {
            "verdict": verdict,
            "missing_steps": missing,
            "max_absolute_error_v": float(peak) if peak is not None else None,
            "worst_steps": [key for key, error in errors.items() if error == peak],
            "points": [{"step": key, "setpoint_v": STEPS[key], "measured_v": float(points[key]),
                        "absolute_error_v": float(error)} for key, error in errors.items()],
        }
    verdicts = {row["verdict"] for row in outputs.values()}
    overall = "FAIL" if "FAIL" in verdicts else "PASS" if verdicts == {"PASS"} else "INCONCLUSIVE"
    return {"scope": "saved_meter_readings", "tolerance_v": float(tolerance), "uncertainty_v": float(uncertainty),
            "outputs": outputs, "worksheet_verdict": overall}


def status_context(paths, *, application=None):
    snapshots = [read_status(path) for path in paths]
    identity = paired_identity(*snapshots, application=application)
    if not {"hardware_profile", "equipment_revision", "running_slot"} <= identity.keys():
        raise ValueError("Expected Founder profile, equipment revision and running slot")
    if identity["uptime_s"][0] == identity["uptime_s"][1]:
        raise ValueError("Expected increasing uptime across the worksheet")
    for status in snapshots:
        pause_evidence(status)
        rest = status.get("rest_mode")
        if (not isinstance(rest, dict) or rest.get("enabled") is not True or
                not reports_all_outputs_off(status) or
                not exact_zero_readings(reported_analog_setpoints(status), FOUNDER_ANALOG_OUTPUT_IDS)):
            raise ValueError("Expected Pause, seven zero duties and two zero analog setpoints")
    return {**identity, "paused_zero_endpoints": True}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("worksheet", type=Path)
    parser.add_argument("--tolerance-v", required=True, help="Maximum allowed absolute error in volts")
    parser.add_argument("--uncertainty-v", default="0", help="Absolute meter uncertainty in volts (default 0)")
    parser.add_argument("--local-status", type=Path, nargs=2, metavar=("BEFORE", "AFTER"),
                        help="Two saved local status JSON files bracketing the measurements")
    parser.add_argument("--application", type=Path, help="Check both status samples against a local Founder binary")
    args = parser.parse_args()
    if args.application and not args.local_status:
        parser.error("--application requires --local-status")
    try:
        with args.worksheet.open(encoding="utf-8-sig", newline="") as stream:
            report = evaluate(stream, args.tolerance_v, args.uncertainty_v)
        if args.local_status:
            report["status_context"] = status_context(args.local_status, application=args.application)
    except (ValueError, OSError, csv.Error) as error:
        parser.exit(2, f"{error}\n")
    print(json.dumps(report, indent=2, allow_nan=False))
    return {"PASS": 0, "FAIL": 1, "INCONCLUSIVE": 2}[report["worksheet_verdict"]]


if __name__ == "__main__":
    raise SystemExit(main())
