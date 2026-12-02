"""Record a paused GROVA bench controller without changing its configuration."""

import argparse
import json
import math
import time
from datetime import datetime, timezone
from http.client import HTTPException
from pathlib import Path
from urllib.error import HTTPError
from urllib.parse import urlencode, urlsplit
from urllib.request import HTTPRedirectHandler, build_opener, urlopen


HISTORY_ROUTES = ("live", "daily", "weekly", "monthly", "summary")
HTTP_PEAK_FIELDS = ("max_build_us", "max_send_us", "max_bytes")
HTTP_TIMING_FIELDS = ("last_build_us", "last_send_us", "last_bytes", *HTTP_PEAK_FIELDS)
HISTORY_PATH = "/api/v1/history"
HISTORY_MIN_INTERVAL_S = 5
HISTORY_MAX_BODY = 1024 * 1024
MEMORY_FLOORS = {
    "heap_low_water": "heap_low_water_min_bytes",
    "largest_heap_block": "largest_free_block_min_bytes",
    "loop_stack_low_water": "loop_stack_low_water_min_bytes",
    "psram_low_water": "psram_low_water_min_bytes",
}


class NoRedirect(HTTPRedirectHandler):
    def redirect_request(self, req, fp, code, msg, headers, newurl):
        return None


def probe_history(get, url):
    status = None
    started = time.monotonic()
    try:
        with get(url, timeout=5) as response:
            status = response.status
            if status != 200:
                return {"status": status, "error": "http_status"}
            advertised_size = response.headers.get("Content-Length")
            size = 0
            while True:
                chunk = response.read1(16384)
                size += len(chunk)
                if size > HISTORY_MAX_BODY:
                    return {"status": status, "error": "body_limit"}
                if time.monotonic() - started >= 10:
                    return {"status": status, "error": "body_deadline"}
                if not chunk:
                    break
            if advertised_size is not None and size != int(advertised_size):
                return {"status": status, "error": "body_length"}
            return {"status": status, "bytes": size}
    except HTTPError as error:
        error.close()
        return {"status": error.code, "error": "http_status"}
    except (OSError, HTTPException, ValueError) as error:
        return {"status": status, "error": type(error).__name__}


def http_timing(row):
    if not isinstance(row, dict):
        return None
    status = row.get("last_status")
    counters = {field: row.get(field) for field in HTTP_TIMING_FIELDS}
    if (type(status) is int and 100 <= status <= 599 and
            all(type(count) is int and 0 <= count < 2**32 for count in counters.values())):
        return {"last_status": status, **counters}
    return None


def history_timings(value):
    if not isinstance(value, dict):
        return {}
    timings = {}
    for route in HISTORY_ROUTES:
        timing = http_timing(value.get(route))
        if timing is not None:
            timings[route] = timing
    return timings


def update_http_peaks(peaks, timing):
    for field in HTTP_PEAK_FIELDS:
        peaks[field] = max(peaks.get(field, 0), timing[field])


def summarize(path):
    with path.open(encoding="utf-8") as source:
        rows = [json.loads(line) for line in source if line.endswith("\n")]
    if not rows or rows[0].get("type") != "start":
        raise ValueError("Missing start record")
    start, last = rows[0], rows[-1]
    samples = [row for row in rows if row["type"] == "sample"]

    def numeric_values(key):
        return [row[key] for row in samples if type(row.get(key)) is int and row[key] >= 0]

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
    status_peaks = {}
    history_peaks = {}
    for row in samples:
        for stage, duration in (row.get("loop_timing") or {}).get("max_stage_us", {}).items():
            stage_peaks[stage] = max(stage_peaks.get(stage, 0), duration)
        status_timing = http_timing(row.get("status_http_timing"))
        if status_timing is not None:
            update_http_peaks(status_peaks, status_timing)
        for route, timing in history_timings(row.get("history_http_timing")).items():
            update_http_peaks(history_peaks.setdefault(route, {}), timing)
    max_sample_gap = max(
        (new["elapsed_s"] - old["elapsed_s"] for old, new in zip(samples, samples[1:])),
        default=None,
    )
    complete = last["type"] == "finished" and last["elapsed_s"] >= start["duration_s"]
    errors = sum(row["type"] == "error" for row in rows)
    history_requests = [row for row in rows if row["type"] == "history_request"]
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
        "status_http_peaks_since_boot": status_peaks,
        "history_http_peaks_since_boot": history_peaks,
        "history_workload": {
            "routes": start.get("history_routes", []),
            "series": start.get("history_series"),
            "requests": len(history_requests),
            "errors": sum("error" in row for row in history_requests),
        },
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


def check_memory_floors(report, floors):
    checks = {}
    for name, required in floors.items():
        measured = report[MEMORY_FLOORS[name]]
        checks[name] = {
            "measured_bytes": measured,
            "required_min_bytes": required,
            "passed": measured is not None and measured >= required,
        }
    return checks


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("origin", nargs="?", help="Controller origin, such as http://192.168.1.115")
    parser.add_argument("--version", help="Expected installed firmware version")
    parser.add_argument("--output", type=Path, help="New JSON Lines file")
    parser.add_argument("--duration", type=int, default=86400, help="Seconds to observe")
    parser.add_argument("--interval", type=int, default=60, help="Seconds between reads")
    parser.add_argument("--history-route", action="append", choices=HISTORY_ROUTES,
                        help="Read one history route per interval, rotating through repeated options")
    parser.add_argument("--history-series", nargs=2, metavar=("SOURCE", "SIGNAL"),
                        help="Read one series from selected aggregate and summary routes")
    parser.add_argument("--report", type=Path, help="Summarize a JSON Lines file without contacting the board")
    for name in MEMORY_FLOORS:
        parser.add_argument(f"--min-{name.replace('_', '-')}-bytes", type=int, metavar="BYTES",
                            help=f"Require this {name.replace('_', ' ')} minimum in an offline report")
    args = parser.parse_args()
    floors = {name: getattr(args, f"min_{name}_bytes") for name in MEMORY_FLOORS}
    floors = {name: value for name, value in floors.items() if value is not None}
    if floors and not args.report:
        parser.error("Memory floors require --report")
    if any(value < 0 for value in floors.values()):
        parser.error("Memory floors must be non-negative byte counts")
    if args.report:
        if args.origin or args.version or args.output or args.history_route or args.history_series:
            parser.error("--report does not take controller options")
        try:
            report = summarize(args.report)
        except (OSError, ValueError, KeyError) as error:
            parser.error(str(error))
        result = 0
        if floors:
            checks = check_memory_floors(report, floors)
            report["memory_floor_checks"] = checks
            report["memory_floors_passed"] = all(check["passed"] for check in checks.values())
            result = int(not report["memory_floors_passed"] or not report["status_checks_passed"] or
                         report["history_workload"]["errors"] > 0)
        print(json.dumps(report, indent=2))
        return result
    if not args.origin or not args.version or not args.output:
        parser.error("Recording requires origin, --version and --output")
    origin = urlsplit(args.origin)
    if (origin.scheme not in ("http", "https") or not origin.hostname or
            origin.username or origin.password or origin.path not in ("", "/") or
            origin.query or origin.fragment or not 1 <= args.interval <= args.duration):
        parser.error("Provide an HTTP origin and a positive interval no longer than the duration")

    history_routes = list(dict.fromkeys(args.history_route or []))
    if history_routes and args.interval < HISTORY_MIN_INTERVAL_S:
        parser.error(f"History workloads require an interval of at least {HISTORY_MIN_INTERVAL_S} seconds")
    if "summary" in history_routes and not args.history_series:
        parser.error("The summary workload requires --history-series SOURCE SIGNAL")
    if args.history_series and not any(route != "live" for route in history_routes):
        parser.error("--history-series requires an aggregate or summary route")
    series_query = ""
    if args.history_series:
        source, signal = args.history_series
        series_query = "?" + urlencode({"source": source, "signal": signal})
    base_url = args.origin.rstrip("/")
    url = base_url + "/api/v1/status"
    history_urls = {
        route: base_url + HISTORY_PATH + (f"/{route}{series_query}" if route != "live" else "")
        for route in history_routes
    }
    get = build_opener(NoRedirect()).open if history_routes else urlopen
    next_history_at = 0
    history_index = 0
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

        record(type="start", firmware=args.version, duration_s=args.duration, interval_s=args.interval,
               history_routes=history_routes, history_series=args.history_series)
        while True:
            elapsed = time.monotonic() - started
            try:
                with get(url, timeout=5) as response:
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
                       status_http_timing=http_timing(status.get("status_http_timing")),
                       history_http_timing=history_timings(status.get("history_http_timing")),
                       valid_sensor_count=sum(any(signal["valid"] for signal in device["signals"])
                                              for device in status["devices"]))
            except (OSError, HTTPException, ValueError, KeyError, TypeError) as error:
                failures += 1
                record(type="error", elapsed_s=round(elapsed, 2), reason=type(error).__name__)
                if samples == 0:
                    record(type="aborted", elapsed_s=round(elapsed, 2), reason="initial_status_unavailable")
                    return 2
            else:
                history_elapsed = time.monotonic() - started
                if (history_routes and status["healthy"] is True and not restarts_or_stalls and
                        next_history_at <= history_elapsed < args.duration):
                    route = history_routes[history_index % len(history_routes)]
                    history_index += 1
                    next_history_at = history_elapsed + args.interval
                    outcome = probe_history(get, history_urls[route])
                    failures += int("error" in outcome)
                    record(type="history_request", elapsed_s=round(history_elapsed, 2), route=route,
                           **outcome)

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
