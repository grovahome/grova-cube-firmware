"""Grade saved electrical samples for a Founder test that requires outputs to stay off."""

import argparse
import csv
from decimal import Decimal
import hashlib
import io
import json
from pathlib import Path
import re

from record_soak import FOUNDER_OUTPUT_IDS


class TraceReader(io.FileIO):
    """Hash exactly the raw bytes consumed by the CSV decoder, including any BOM."""

    def __init__(self, path):
        super().__init__(path, "rb")
        self.digest = hashlib.sha256()

    def readinto(self, buffer):
        count = super().readinto(buffer)
        if count:
            self.digest.update(memoryview(buffer)[:count])
        return count


def measurement(value):
    # Keep every threshold comparison and uncertainty sum exact in the
    # default Decimal context. Accept fixed point data in instrument units.
    if not isinstance(value, str) or not re.fullmatch(r"[+-]?[0-9]{1,12}(?:\.[0-9]{1,12})?", value):
        raise ValueError("Expected a fixed point measurement with up to 12 digits on either side of the point")
    return Decimal(value)


def analyze(stream, channels, cover_ms, max_gap_ms, time_uncertainty_ms, *,
            require_all_outputs=False, min_pulse_ms=None):
    start, end = map(measurement, cover_ms)
    gap, uncertainty = map(measurement, (max_gap_ms, time_uncertainty_ms))
    if start >= end or gap <= 0 or uncertainty < 0:
        raise ValueError("Invalid requested interval, sample gap or timestamp uncertainty")
    pulse = measurement(min_pulse_ms) if min_pulse_ms is not None else None
    if pulse is not None and not 0 < pulse <= end - start:
        raise ValueError("Minimum pulse width must be positive and fit in the requested interval")
    limits, observations = {}, {}
    for port, off, on, error in channels:
        if port not in FOUNDER_OUTPUT_IDS or port in limits:
            raise ValueError("Expected a unique Founder output for each channel")
        low, high, delta = map(measurement, (off, on, error))
        if low == high or delta < 0:
            raise ValueError("Expected distinct thresholds and a nonnegative level uncertainty")
        direction = 1 if high > low else -1
        limits[port] = (direction, low * direction, high * direction, delta)
        observations[port] = {"off_level": off, "on_level": on, "level_uncertainty": error,
                              "confirmed_on_samples": 0, "ambiguous_samples": 0}
    if not limits or (require_all_outputs and limits.keys() != FOUNDER_OUTPUT_IDS):
        raise ValueError("Missing required Founder output channels")

    reader = csv.reader(stream, strict=True)
    header = next(reader, [])
    ports = header[1:]
    if (not header or header[0] != "time_ms" or len(ports) != len(limits) or set(ports) != limits.keys()):
        raise ValueError("Expected time_ms followed by exactly the named output columns")
    first = previous = None
    samples = interior = 0
    largest_gap = Decimal(0)
    for row in reader:
        if len(row) != len(header):
            raise ValueError(f"Wrong number of samples at row {reader.line_num}")
        stamp = measurement(row[0])
        if previous is None:
            first = stamp
        else:
            if stamp <= previous:
                raise ValueError("Expected strictly increasing timestamps")
            largest_gap = max(largest_gap, stamp - previous)
        previous = stamp
        samples += 1
        if start <= stamp - uncertainty and stamp + uncertainty <= end:
            interior += 1
        for port, raw in zip(ports, row[1:]):
            direction, off, on, delta = limits[port]
            value = measurement(raw) * direction
            if value + delta <= off:
                continue
            channel = observations[port]
            if value - delta >= on:
                channel["confirmed_on_samples"] += 1
            else:
                channel["ambiguous_samples"] += 1
            channel.setdefault("first_unconfirmed_off_ms", row[0])
    if samples < 2:
        raise ValueError("Need at least two trace samples")

    # Grade the entire submitted trace. The requested interval is a
    # minimum coverage requirement, never a filter that hides an edge.
    worst_gap = largest_gap + 2 * uncertainty
    covers = first + uncertainty <= start and previous - uncertainty >= end and interior > 0
    if any(port["confirmed_on_samples"] for port in observations.values()):
        verdict, reason = "FAIL", "energized_sample"
    elif not covers:
        verdict, reason = "INCONCLUSIVE", "insufficient_coverage"
    elif worst_gap > gap:
        verdict, reason = "INCONCLUSIVE", "sampling_gap_exceeded"
    elif pulse is not None and worst_gap >= pulse:
        # At equality both observations could land on pulse boundaries.
        verdict, reason = "INCONCLUSIVE", "pulse_can_fit_between_samples"
    elif any(port["ambiguous_samples"] for port in observations.values()):
        verdict, reason = "INCONCLUSIVE", "ambiguous_level"
    else:
        verdict, reason = "PASS", "all_samples_off"
    return {"scope": "sampled_off_trace", "all_outputs": limits.keys() == FOUNDER_OUTPUT_IDS,
            **({"min_pulse_ms": min_pulse_ms} if pulse is not None else {}),
            "electrical_verdict": verdict, "reason": reason, "channels": observations,
            "sample_count": samples, "samples_inside_interval": interior, "required_interval_ms": list(cover_ms),
            "trace_interval_ms": [format(first, "f"), format(previous, "f")], "coverage_met": covers,
            "time_uncertainty_ms": time_uncertainty_ms, "worst_case_gap_ms": format(worst_gap, "f"),
            "allowed_gap_ms": max_gap_ms}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("trace", type=Path)
    parser.add_argument("--channel", required=True, action="append", nargs=4,
                        metavar=("PORT", "OFF", "ON", "LEVEL_ERROR"), help="Repeat once per named output column")
    parser.add_argument("--require-all-outputs", action="store_true", help="Require all seven Founder outputs")
    parser.add_argument("--expect-trace-sha256", metavar="HEX",
                        help="Require the exact CSV bytes recorded for the observation")
    parser.add_argument("--cover-ms", nargs=2, metavar=("START", "END"), required=True,
                        help="Minimum required interval on the trace clock. All samples are graded.")
    parser.add_argument("--max-gap-ms", required=True)
    parser.add_argument("--min-pulse-ms", help="Require the worst-case gap to be shorter than this pulse width")
    parser.add_argument("--time-uncertainty-ms", required=True, help="Absolute uncertainty per timestamp")
    args = parser.parse_args()
    try:
        expected = args.expect_trace_sha256
        if expected is not None and not re.fullmatch(r"[0-9a-fA-F]{64}", expected):
            raise ValueError("Expected a 64-digit trace SHA-256")
        with TraceReader(args.trace) as raw, io.TextIOWrapper(io.BufferedReader(raw), encoding="utf-8-sig", newline="") as stream:
            report = analyze(stream, args.channel, args.cover_ms, args.max_gap_ms, args.time_uncertainty_ms,
                             require_all_outputs=args.require_all_outputs, min_pulse_ms=args.min_pulse_ms)
            digest = raw.digest.hexdigest()
        if expected is not None and expected.lower() != digest:
            raise ValueError("Trace SHA-256 differs from the expected observation")
        report.update(trace_sha256=digest, trace_digest_matched=expected is not None)
    except (ValueError, OSError, csv.Error) as error:
        parser.exit(2, f"{error}\n")
    print(json.dumps(report, indent=2))
    return {"PASS": 0, "FAIL": 1, "INCONCLUSIVE": 2}[report["electrical_verdict"]]


if __name__ == "__main__":
    raise SystemExit(main())
