"""Record a paused GROVA bench controller without changing its configuration."""

import argparse
import json
import math
import time
from datetime import datetime, timezone
from pathlib import Path
from urllib.error import URLError
from urllib.parse import urlsplit
from urllib.request import urlopen


HISTORY_ROUTES = ("live", "daily", "weekly", "monthly", "summary")
HISTORY_PEAK_FIELDS = ("max_build_us", "max_send_us", "max_bytes")
HISTORY_TIMING_FIELDS = ("last_build_us", "last_send_us", "last_bytes", *HISTORY_PEAK_FIELDS)


def history_timings(value):
    timings = {}
    if not isinstance(value, dict):
        return timings
    for route in HISTORY_ROUTES:
        row = value.get(route)
        if not isinstance(row, dict):
            continue
        status = row.get("last_status")
        counters = {field: row.get(field) for field in HISTORY_TIMING_FIELDS}
        if (type(status) is int and 100 <= status <= 599 and
                all(type(count) is int and 0 <= count < 2**32 for count in counters.values())):
            timings[route] = {"last_status": status, **counters}
    return timings


def summarize(path):
    with path.open(encoding="utf-8") as source:
        rows = [json.loads(line) for line in source if line.endswith("\n")]
    if not rows or rows[0].get("type") != "start":
        raise ValueError("Missing start record")
    start, last = rows[0], rows[-1]
    samples = [row for row in rows if row["type"] == "sample"]

    def numeric_values(key):
        return [row[key] for row in samples if isinstance(row.get(key), (int, float))]

    heaps = numeric_values("free_heap")
    heap_low_water = numeric_values("minimum_free_heap")
    loop_stack_low_water = numeric_values("minimum_free_loop_stack")
    blocks = numeric_values("largest_free_heap_block")
    psram = numeric_values("free_psram")
    psram_low_water = numeric_values("minimum_free_psram")
    psram_blocks = numeric_values("largest_free_psram_block")
    sensors = numeric_values("valid_sensor_count")
    mqtt_connect_peaks = numeric_values("mqtt_max_connect_ms")
    loop_peak = max(
        (row["loop_timing"] for row in samples if row.get("loop_timing")),
        key=lambda item: item.get("max_us", 0), default=None,
    )
    stage_peaks = {}
    history_peaks = {}
    for row in samples:
        for stage, duration in (row.get("loop_timing") or {}).get("max_stage_us", {}).items():
            stage_peaks[stage] = max(stage_peaks.get(stage, 0), duration)
        for route, timing in history_timings(row.get("history_http_timing")).items():
            peaks = history_peaks.setdefault(route, {})
            for field in HISTORY_PEAK_FIELDS:
                peaks[field] = max(peaks.get(field, 0), timing[field])
    max_sample_gap = max(
        (new["elapsed_s"] - old["elapsed_s"] for old, new in zip(samples, samples[1:])),
        default=None,
    )
    complete = last["type"] == "finished" and last["elapsed_s"] >= start["duration_s"]
    errors = sum(row["type"] == "error" for row in rows)
    unhealthy_samples = sum(row["healthy"] is not True for row in samples)
    discontinuities = sum(row["type"] == "uptime_discontinuity" for row in rows)
    return {
        "firmware": start["firmware"],
        "firmware_elf_sha256": samples[0].get("firmware_elf_sha256") if samples else None,
        "equipment_revision": samples[0].get("equipment_revision") if samples else None,
        "requested_duration_s": start["duration_s"],
        "interval_s": start["interval_s"],
        "recorded_duration_s": last.get("elapsed_s", 0),
        "complete": complete,
        "status_checks_passed": complete and bool(samples) and not (errors or unhealthy_samples or discontinuities),
        "terminal_record": last["type"] if last["type"] in ("finished", "aborted") else None,
        "samples": len(samples),
        "errors": errors,
        "unhealthy_samples": unhealthy_samples,
        "uptime_discontinuities": discontinuities,
        "max_sample_gap_s": round(max_sample_gap, 2) if max_sample_gap is not None else None,
        "free_heap_first_bytes": heaps[0] if heaps else None,
        "free_heap_last_bytes": heaps[-1] if heaps else None,
        "free_heap_min_bytes": min(heaps, default=None),
        "heap_low_water_min_bytes": min(heap_low_water, default=None),
        "loop_stack_low_water_min_bytes": min(loop_stack_low_water, default=None),
        "largest_free_block_min_bytes": min(blocks, default=None),
        "free_psram_first_bytes": psram[0] if psram else None,
        "free_psram_last_bytes": psram[-1] if psram else None,
        "free_psram_min_bytes": min(psram, default=None),
        "psram_low_water_min_bytes": min(psram_low_water, default=None),
        "largest_free_psram_block_min_bytes": min(psram_blocks, default=None),
        "valid_sensors_min": min(sensors, default=None),
        "loop_peak": loop_peak,
        "max_stage_us": stage_peaks,
        "mqtt_connect_peak_since_boot_ms": max(mqtt_connect_peaks, default=None),
        "history_http_peaks_since_boot": history_peaks,
    }


def reports_all_outputs_off(status):
    try:
        auxiliary = status["outputs"]
        if not isinstance(auxiliary, list) or len(auxiliary) != 5:
            return False
        duty = [output["percent"] for output in auxiliary]
        duty.extend(status[fan]["current_pct"] for fan in ("fan1", "fan2"))
    except (KeyError, TypeError):
        return False
    return all(type(value) in (int, float) and value == 0 for value in duty)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("origin", nargs="?", help="Controller origin, such as http://192.168.1.115")
    parser.add_argument("--version", help="Expected installed firmware version")
    parser.add_argument("--output", type=Path, help="New JSON Lines file")
    parser.add_argument("--duration", type=int, default=86400, help="Seconds to observe")
    parser.add_argument("--interval", type=int, default=60, help="Seconds between reads")
    parser.add_argument("--report", type=Path, help="Summarize a JSON Lines file without contacting the board")
    args = parser.parse_args()
    if args.report:
        if args.origin or args.version or args.output:
            parser.error("--report does not take controller options")
        try:
            print(json.dumps(summarize(args.report), indent=2))
        except (OSError, ValueError, KeyError) as error:
            parser.error(str(error))
        return 0
    if not args.origin or not args.version or not args.output:
        parser.error("Recording requires origin, --version and --output")
    origin = urlsplit(args.origin)
    if (origin.scheme not in ("http", "https") or not origin.hostname or
            origin.username or origin.password or origin.path not in ("", "/") or
            origin.query or origin.fragment or not 1 <= args.interval <= args.duration):
        parser.error("Provide an HTTP origin and a positive interval no longer than the duration")

    url = args.origin.rstrip("/") + "/api/v1/status"
    started = time.monotonic()
    expected_identity = None
    expected_equipment_revision = None
    expected_elf_sha256 = None
    baseline_uptime = None
    previous_uptime = None
    restarts_or_stalls = 0
    failures = 0
    samples = 0

    with args.output.open("x", encoding="utf-8", buffering=1) as output:
        def record(**fields):
            output.write(json.dumps({"at": datetime.now(timezone.utc).isoformat(), **fields}) + "\n")

        record(type="start", firmware=args.version, duration_s=args.duration, interval_s=args.interval)
        while True:
            elapsed = time.monotonic() - started
            try:
                with urlopen(url, timeout=5) as response:
                    status = json.load(response)
                identity = status["cube_id"]
                if expected_identity is None:
                    expected_identity = identity
                if (identity != expected_identity or status["firmware_version"] != args.version or
                        status["rest_mode"]["enabled"] is not True or
                        not reports_all_outputs_off(status)):
                    record(type="aborted", elapsed_s=round(elapsed, 2), reason="controller_state_changed")
                    return 2
                equipment_revision = status.get("equipment_revision")
                if type(equipment_revision) is not int or not 0 <= equipment_revision < 2**32:
                    record(type="aborted", elapsed_s=round(elapsed, 2), reason="equipment_revision_unavailable")
                    return 2
                elf_sha256 = status.get("firmware_elf_sha256")
                if "firmware_elf_sha256" in status:
                    if (not isinstance(elf_sha256, str) or len(elf_sha256) != 64 or
                            any(char not in "0123456789abcdefABCDEF" for char in elf_sha256)):
                        record(type="aborted", elapsed_s=round(elapsed, 2), reason="invalid_firmware_build")
                        return 2
                    elf_sha256 = elf_sha256.lower()
                if expected_equipment_revision is None:
                    expected_equipment_revision = equipment_revision
                    expected_elf_sha256 = elf_sha256
                elif equipment_revision != expected_equipment_revision:
                    record(type="aborted", elapsed_s=round(elapsed, 2), reason="equipment_revision_changed",
                           expected_revision=expected_equipment_revision, equipment_revision=equipment_revision)
                    return 2
                if elf_sha256 != expected_elf_sha256:
                    record(type="aborted", elapsed_s=round(elapsed, 2), reason="firmware_build_changed")
                    return 2
                uptime = status["uptime_s"]
                if not isinstance(uptime, int) or uptime < 0:
                    raise ValueError("invalid uptime")
                if baseline_uptime is None:
                    baseline_uptime = uptime - elapsed
                elif uptime < previous_uptime or uptime < baseline_uptime + elapsed - 5:
                    restarts_or_stalls += 1
                    baseline_uptime = uptime - elapsed
                    record(type="uptime_discontinuity", elapsed_s=round(elapsed, 2), uptime_s=uptime)
                previous_uptime = uptime
                if status["healthy"] is not True:
                    failures += 1
                samples += 1
                mqtt_status = status.get("mqtt")
                if not isinstance(mqtt_status, dict):
                    mqtt_status = {}
                record(type="sample", elapsed_s=round(elapsed, 2), uptime_s=uptime,
                       equipment_revision=equipment_revision,
                       firmware_elf_sha256=elf_sha256,
                       healthy=status["healthy"], warning=status["warning"],
                       reset_reason=status.get("reset_reason"), free_heap=status.get("free_heap"),
                       minimum_free_heap=status.get("minimum_free_heap"),
                       minimum_free_loop_stack=status.get("minimum_free_loop_stack"),
                       largest_free_heap_block=status.get("largest_free_heap_block"),
                       free_psram=status.get("free_psram"),
                       minimum_free_psram=status.get("minimum_free_psram"),
                       largest_free_psram_block=status.get("largest_free_psram_block"),
                       loop_timing=status.get("loop_timing"),
                       mqtt_last_connect_ms=mqtt_status.get("last_connect_ms"),
                       mqtt_max_connect_ms=mqtt_status.get("max_connect_ms"),
                       history_http_timing=history_timings(status.get("history_http_timing")),
                       valid_sensor_count=sum(any(signal["valid"] for signal in device["signals"])
                                              for device in status["devices"]))
            except (URLError, TimeoutError, ValueError, KeyError, TypeError) as error:
                failures += 1
                record(type="error", elapsed_s=round(elapsed, 2), reason=type(error).__name__)
                if samples == 0:
                    record(type="aborted", elapsed_s=round(elapsed, 2), reason="initial_status_unavailable")
                    return 2

            elapsed_now = time.monotonic() - started
            if elapsed >= args.duration:
                break
            next_tick = min(args.duration, (math.floor(elapsed_now / args.interval) + 1) * args.interval)
            time.sleep(max(0, started + next_tick - time.monotonic()))

        record(type="finished", elapsed_s=round(time.monotonic() - started, 2), samples=samples,
               failures=failures, uptime_discontinuities=restarts_or_stalls)
    return int(bool(failures or restarts_or_stalls))


if __name__ == "__main__":
    raise SystemExit(main())
