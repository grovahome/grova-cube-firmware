"""Record a paused GROVA bench controller without changing its configuration."""

import argparse
import json
import math
import time
from collections import Counter
from datetime import datetime, timezone
from http.client import HTTPException
from pathlib import Path
from urllib.error import HTTPError
from urllib.parse import urlencode, urlsplit
from urllib.request import HTTPRedirectHandler, build_opener


STATUS_PATH = "/api/v1/status"
HISTORY_PATHS = {
    "live": "/api/v1/history",
    "daily": "/api/v1/history/daily",
    "weekly": "/api/v1/history/weekly",
    "monthly": "/api/v1/history/monthly",
    "summary": "/api/v1/history/summary",
}
HISTORY_ROUTES = tuple(HISTORY_PATHS)
PREVIEW_ROUTES = ("automation_saved", "automation_draft", "profile_bindings", "profile_import")
SNAPSHOT_PATHS = {
    "events": "/api/v1/events",
    "signals": "/api/v1/signals",
    "equipment_configuration": "/api/v1/configuration",
    "virtual_sensor_configuration": "/api/v1/virtual-sensors/configuration",
}
SNAPSHOT_ROUTES = tuple(SNAPSHOT_PATHS)
TIMING_PEAK_FIELDS = ("max_build_us", "max_send_us", "max_bytes")
HTTP_TIMING_FIELDS = ("last_build_us", "last_send_us", "last_bytes", *TIMING_PEAK_FIELDS)
HTTP_COUNT_FIELDS = ("response_count", "unavailable_count")
CONTROL_COUNT_FIELDS = ("response_count", "fallback_count")
MQTT_TELEMETRY_REQUIRED_FIELDS = ("last_build_us", "max_build_us", "last_bytes", "max_bytes")
MQTT_TELEMETRY_COUNT_FIELDS = ("telemetry_build_failures", "telemetry_oversize_skips",
                               "telemetry_publish_failures")
CUTOFF_TIMING_FIELDS = ("deadline_count", "last_lag_us", "max_lag_us")
UINT32_MAX = (1 << 32) - 1
WORKLOAD_MIN_INTERVAL_S = 5
WORKLOAD_MAX_BODY = 1024 * 1024
STATUS_MAX_BODY = 1024 * 1024
HTTP_BODY_DEADLINE_S = 10
FOUNDER_AUX_OUTPUT_IDS = frozenset(("OUT12_1", "OUT5_1", "OUT12_2", "0_10V_OUT_1", "0_10V_OUT_2"))
MEMORY_FLOORS = {
    "heap_low_water": "heap_low_water_min_bytes",
    "largest_heap_block": "largest_free_block_min_bytes",
    "loop_stack_low_water": "loop_stack_low_water_min_bytes",
    "psram_low_water": "psram_low_water_min_bytes",
    "largest_psram_block": "largest_free_psram_block_min_bytes",
}
SAMPLE_MINIMUMS = {
    "free_heap": "free_heap_min_bytes",
    "minimum_free_heap": "heap_low_water_min_bytes",
    "minimum_free_loop_stack": "loop_stack_low_water_min_bytes",
    "largest_free_heap_block": "largest_free_block_min_bytes",
    "free_psram": "free_psram_min_bytes",
    "minimum_free_psram": "psram_low_water_min_bytes",
    "largest_free_psram_block": "largest_free_psram_block_min_bytes",
    "valid_sensor_count": "valid_sensors_min",
}


class NoRedirect(HTTPRedirectHandler):
    def redirect_request(self, req, fp, code, msg, headers, newurl):
        return None


class ResponseBodyError(ValueError):
    pass


def bounded_chunks(response, max_bytes, started):
    header = response.headers.get("Content-Length")
    advertised_size = int(header) if header is not None else None
    if advertised_size is not None and advertised_size > max_bytes:
        raise ResponseBodyError("body_limit")
    size = 0
    while True:
        chunk = response.read1(16384)
        size += len(chunk)
        if size > max_bytes:
            raise ResponseBodyError("body_limit")
        if time.monotonic() - started >= HTTP_BODY_DEADLINE_S:
            raise ResponseBodyError("body_deadline")
        if not chunk:
            break
        yield chunk
    if advertised_size is not None and size != advertised_size:
        raise ResponseBodyError("body_length")


def read_status(get, url):
    started = time.monotonic()
    with get(url, timeout=5) as response:
        if response.status != 200:
            raise ResponseBodyError("http_status")
        status = json.loads(b"".join(bounded_chunks(response, STATUS_MAX_BODY, started)))
    if not isinstance(status, dict):
        raise ValueError("Expected a status object")
    return status


def probe_workload(get, url):
    status = None
    started = time.monotonic()
    try:
        with get(url, timeout=5) as response:
            status = response.status
            if status != 200:
                return {"status": status, "error": "http_status"}
            size = sum(len(chunk) for chunk in bounded_chunks(response, WORKLOAD_MAX_BODY, started))
            return {"status": status, "bytes": size}
    except HTTPError as error:
        error.close()
        return {"status": error.code, "error": "http_status"}
    except ResponseBodyError as error:
        return {"status": status, "error": str(error)}
    except (OSError, HTTPException, ValueError) as error:
        return {"status": status, "error": type(error).__name__}


def uint32_fields(row, fields):
    if not isinstance(row, dict):
        return {}
    values = {field: row.get(field) for field in fields}
    return {field: value for field, value in values.items()
            if type(value) is int and 0 <= value <= UINT32_MAX}


def http_timing(row, count_fields=HTTP_COUNT_FIELDS):
    if not isinstance(row, dict):
        return None
    status = row.get("last_status")
    counters = uint32_fields(row, HTTP_TIMING_FIELDS)
    if type(status) is int and 100 <= status <= 599 and len(counters) == len(HTTP_TIMING_FIELDS):
        counts = uint32_fields(row, count_fields)
        if (len(counts) == len(count_fields) and
                all(count <= counts["response_count"] for count in counts.values())):
            counters.update(counts)
        return {"last_status": status, **counters}
    return None


def route_timings(value, routes):
    if not isinstance(value, dict):
        return {}
    timings = {}
    for route in routes:
        timing = http_timing(value.get(route))
        if timing is not None:
            timings[route] = timing
    return timings


def mqtt_telemetry_timing(row):
    timing = uint32_fields(row, MQTT_TELEMETRY_REQUIRED_FIELDS + ("last_send_us", "max_send_us"))
    if not all(field in timing for field in MQTT_TELEMETRY_REQUIRED_FIELDS):
        return None
    if "max_send_us" not in timing:
        timing.pop("last_send_us", None)
    return timing


def mqtt_telemetry_counts(row):
    counts = uint32_fields(row, MQTT_TELEMETRY_COUNT_FIELDS)
    return counts if len(counts) == len(MQTT_TELEMETRY_COUNT_FIELDS) else None


def cutoff_timing(row):
    timing = uint32_fields(row, CUTOFF_TIMING_FIELDS)
    if (len(timing) == len(CUTOFF_TIMING_FIELDS) and timing["deadline_count"] > 0 and
            timing["last_lag_us"] <= timing["max_lag_us"]):
        return timing
    return None


def update_timing_peaks(peaks, timing):
    for field in TIMING_PEAK_FIELDS:
        if field in timing:
            peaks[field] = max(peaks.get(field, 0), timing[field])


class CountWindow:
    def __init__(self, fields=HTTP_COUNT_FIELDS):
        self.fields = fields
        self.first = self.last = None
        self.samples = 0
        self.decreased = False

    def record(self, counters):
        if not counters or not all(field in counters for field in self.fields):
            return
        current = {field: counters[field] for field in self.fields}
        if self.first is None:
            self.first = current
        elif any(current[field] < self.last[field] for field in self.fields):
            self.decreased = True
        self.last = current
        self.samples += 1

    def summarize(self):
        if self.first is None:
            return None
        delta = None
        if self.samples > 1 and not self.decreased and UINT32_MAX not in self.last.values():
            delta = {field: self.last[field] - self.first[field] for field in self.fields}
        return {"first": self.first, "last": self.last, "samples": self.samples,
                "decreased": self.decreased, "delta": delta}


def summarize(path):
    with path.open(encoding="utf-8") as source:
        # The recorder can still be appending the final line.
        rows = (json.loads(line) for line in source if line.endswith("\n"))
        start = next(rows, None)
        if not start or start.get("type") != "start":
            raise ValueError("Missing start record")
        return summarize_rows(start, rows)


def summarize_rows(start, rows):
    counts = Counter()
    last = start
    first_sample = None
    unhealthy_samples = 0
    workload_errors = Counter()
    workload_routes = {"history_request": HISTORY_ROUTES, "snapshot_request": SNAPSHOT_ROUTES}
    workload_read_peaks = {kind: {} for kind in workload_routes}
    status_read_peak = None
    previous_elapsed = max_sample_gap = None
    first_levels, last_levels, minima = {}, {}, {}
    mqtt_connect_peak = mqtt_service_peak = cutoff_lag_peak = loop_peak = None
    stage_peaks = {}
    status_peaks = {}
    control_peaks = {}
    status_counts = CountWindow()
    control_counts = CountWindow(CONTROL_COUNT_FIELDS)
    mqtt_publish_peaks = {}
    mqtt_publish_counts = CountWindow(MQTT_TELEMETRY_COUNT_FIELDS)
    cutoff_counts = CountWindow(("deadline_count",))
    route_groups = {"history": HISTORY_ROUTES, "preview": PREVIEW_ROUTES, "snapshot": SNAPSHOT_ROUTES}
    route_peaks = {group: {} for group in route_groups}
    route_counts = {group: {} for group in route_groups}
    for row in rows:
        last = row
        kind = row["type"]
        counts[kind] += 1
        read_ms = row.get("read_ms")
        has_read_time = type(read_ms) is int and read_ms >= 0
        if kind in workload_routes:
            workload_errors[kind] += "error" in row
            route = row.get("route")
            if has_read_time and route in workload_routes[kind]:
                peaks = workload_read_peaks[kind]
                peaks[route] = max(peaks.get(route, 0), read_ms)
        if kind != "sample":
            continue
        if has_read_time:
            status_read_peak = read_ms if status_read_peak is None else max(status_read_peak, read_ms)

        if first_sample is None:
            first_sample = row
        unhealthy_samples += row["healthy"] is not True
        elapsed = row["elapsed_s"]
        if previous_elapsed is not None:
            gap = elapsed - previous_elapsed
            max_sample_gap = gap if max_sample_gap is None else max(max_sample_gap, gap)
        previous_elapsed = elapsed

        for key in SAMPLE_MINIMUMS:
            value = row.get(key)
            if type(value) is int and value >= 0:
                minima[key] = min(minima.get(key, value), value)
                if key in ("free_heap", "free_psram"):
                    first_levels.setdefault(key, value)
                    last_levels[key] = value
        mqtt_connect = row.get("mqtt_max_connect_ms")
        if type(mqtt_connect) is int and mqtt_connect >= 0:
            mqtt_connect_peak = mqtt_connect if mqtt_connect_peak is None else max(mqtt_connect_peak, mqtt_connect)
        mqtt_service = row.get("mqtt_max_service_us")
        if type(mqtt_service) is int and mqtt_service >= 0:
            mqtt_service_peak = mqtt_service if mqtt_service_peak is None else max(mqtt_service_peak, mqtt_service)
        mqtt_publish_timing = mqtt_telemetry_timing(row.get("mqtt_telemetry_timing"))
        if mqtt_publish_timing is not None:
            update_timing_peaks(mqtt_publish_peaks, mqtt_publish_timing)
        mqtt_publish_counts.record(mqtt_telemetry_counts(row.get("mqtt_telemetry_counts")))
        cutoff = cutoff_timing(row.get("timed_digital_cutoff"))
        if cutoff is not None:
            lag = cutoff["max_lag_us"]
            cutoff_lag_peak = lag if cutoff_lag_peak is None else max(cutoff_lag_peak, lag)
            cutoff_counts.record(cutoff)

        loop = row.get("loop_timing") or {}
        if loop and (loop_peak is None or loop.get("max_us", 0) > loop_peak.get("max_us", 0)):
            loop_peak = loop
        for stage, duration in loop.get("max_stage_us", {}).items():
            stage_peaks[stage] = max(stage_peaks.get(stage, 0), duration)
        status_timing = http_timing(row.get("status_http_timing"))
        if status_timing is not None:
            update_timing_peaks(status_peaks, status_timing)
            status_counts.record(status_timing)
        control_timing = http_timing(row.get("control_http_timing"), CONTROL_COUNT_FIELDS)
        if control_timing is not None:
            update_timing_peaks(control_peaks, control_timing)
            control_counts.record(control_timing)
        for group, routes in route_groups.items():
            timings = route_timings(row.get(f"{group}_http_timing"), routes)
            for route, timing in timings.items():
                update_timing_peaks(route_peaks[group].setdefault(route, {}), timing)
                if "response_count" in timing:
                    windows = route_counts[group]
                    if route not in windows:
                        windows[route] = CountWindow()
                    windows[route].record(timing)
    first_sample = first_sample or {}
    complete = last["type"] == "finished" and last["elapsed_s"] >= start["duration_s"]
    errors = counts["error"]
    discontinuities = counts["uptime_discontinuity"]
    return {
        "firmware": start["firmware"],
        "cube_id": first_sample.get("cube_id"),
        "firmware_elf_sha256": first_sample.get("firmware_elf_sha256"),
        "boot_session_id": first_sample.get("boot_session_id"),
        "equipment_revision": first_sample.get("equipment_revision"),
        "requested_duration_s": start["duration_s"],
        "interval_s": start["interval_s"],
        "recorded_duration_s": last.get("elapsed_s", 0),
        "complete": complete,
        "status_checks_passed": complete and counts["sample"] > 0 and
        not (errors or unhealthy_samples or discontinuities),
        "terminal_record": last["type"] if last["type"] in ("finished", "aborted") else None,
        "samples": counts["sample"],
        "errors": errors,
        "unhealthy_samples": unhealthy_samples,
        "uptime_discontinuities": discontinuities,
        "max_sample_gap_s": round(max_sample_gap, 2) if max_sample_gap is not None else None,
        "status_read_peak_ms": status_read_peak,
        "free_heap_first_bytes": first_levels.get("free_heap"),
        "free_heap_last_bytes": last_levels.get("free_heap"),
        "free_psram_first_bytes": first_levels.get("free_psram"),
        "free_psram_last_bytes": last_levels.get("free_psram"),
        **{summary_key: minima.get(key) for key, summary_key in SAMPLE_MINIMUMS.items()},
        "loop_peak": loop_peak,
        "max_stage_us": stage_peaks,
        "mqtt_connect_peak_since_boot_ms": mqtt_connect_peak,
        "mqtt_service_peak_since_boot_us": mqtt_service_peak,
        "mqtt_telemetry_peaks_since_boot": mqtt_publish_peaks,
        "mqtt_telemetry_counts": mqtt_publish_counts.summarize(),
        "timed_digital_cutoff_peak_since_boot_us": cutoff_lag_peak,
        "timed_digital_cutoff_counts": cutoff_counts.summarize(),
        "status_http_peaks_since_boot": status_peaks,
        "control_http_peaks_since_boot": control_peaks,
        "history_http_peaks_since_boot": route_peaks["history"],
        "preview_http_peaks_since_boot": route_peaks["preview"],
        "snapshot_http_peaks_since_boot": route_peaks["snapshot"],
        "status_http_counts": status_counts.summarize(),
        "control_http_counts": control_counts.summarize(),
        "history_http_counts": {route: window.summarize() for route, window in route_counts["history"].items()},
        "preview_http_counts": {route: window.summarize() for route, window in route_counts["preview"].items()},
        "snapshot_http_counts": {route: window.summarize() for route, window in route_counts["snapshot"].items()},
        "history_workload": {
            "routes": start.get("history_routes", []),
            "series": start.get("history_series"),
            "requests": counts["history_request"],
            "errors": workload_errors["history_request"],
            "read_peaks_ms": workload_read_peaks["history_request"],
        },
        "snapshot_workload": {
            "routes": start.get("snapshot_routes", []),
            "requests": counts["snapshot_request"],
            "errors": workload_errors["snapshot_request"],
            "read_peaks_ms": workload_read_peaks["snapshot_request"],
        },
    }


def reports_all_outputs_off(status):
    try:
        auxiliary = status["outputs"]
        if (not isinstance(auxiliary, list) or len(auxiliary) != len(FOUNDER_AUX_OUTPUT_IDS) or
                {output["id"] for output in auxiliary} != FOUNDER_AUX_OUTPUT_IDS):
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
    parser.add_argument("--snapshot-route", action="append", choices=SNAPSHOT_ROUTES,
                        help="Rotate this download with other read-only workloads, one request per interval")
    parser.add_argument("--report", type=Path, help="Summarize a JSON Lines file without contacting the board")
    parser.add_argument("--max-cutoff-lag-us", type=int, metavar="MICROSECONDS",
                        help="Require a measured timed digital deadline lag within this limit in an offline report")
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
    cutoff_limit = args.max_cutoff_lag_us
    if cutoff_limit is not None and (not args.report or cutoff_limit < 0):
        parser.error("Cutoff lag requires --report and a non-negative microsecond limit")
    if args.report:
        if args.origin or args.version or args.output or args.history_route or args.history_series or args.snapshot_route:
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
        if cutoff_limit is not None:
            measured = report["timed_digital_cutoff_peak_since_boot_us"]
            report["cutoff_lag_check"] = {
                "measured_us": measured, "required_max_us": cutoff_limit,
                "passed": measured is not None and measured < UINT32_MAX and measured <= cutoff_limit,
            }
        if floors or cutoff_limit is not None:
            result = int(not report.get("memory_floors_passed", True) or
                         not report.get("cutoff_lag_check", {}).get("passed", True) or
                         not report["status_checks_passed"] or report["history_workload"]["errors"] > 0 or
                         report["snapshot_workload"]["errors"] > 0)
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
    snapshot_routes = list(dict.fromkeys(args.snapshot_route or []))
    if (history_routes or snapshot_routes) and args.interval < WORKLOAD_MIN_INTERVAL_S:
        parser.error(f"Read-only workloads require an interval of at least {WORKLOAD_MIN_INTERVAL_S} seconds")
    if "summary" in history_routes and not args.history_series:
        parser.error("The summary workload requires --history-series SOURCE SIGNAL")
    if args.history_series and not any(route != "live" for route in history_routes):
        parser.error("--history-series requires an aggregate or summary route")
    series_query = ""
    if args.history_series:
        source, signal = args.history_series
        series_query = "?" + urlencode({"source": source, "signal": signal})
    base_url = args.origin.rstrip("/")
    url = base_url + STATUS_PATH
    workload = [
        ("history_request", route, HISTORY_PATHS[route] + (series_query if route != "live" else ""))
        for route in history_routes
    ]
    workload.extend(("snapshot_request", route, SNAPSHOT_PATHS[route]) for route in snapshot_routes)
    get = build_opener(NoRedirect()).open
    next_workload_at = 0
    workload_index = 0
    started = time.monotonic()
    expected_identity = None
    expected_equipment_revision = None
    expected_elf_sha256 = None
    expected_boot_session_id = None
    baseline_uptime = None
    previous_uptime = None
    restarts_or_stalls = 0
    failures = 0
    samples = 0

    with args.output.open("x", encoding="utf-8", buffering=1) as output:
        def record(**fields):
            output.write(json.dumps({"at": datetime.now(timezone.utc).isoformat(), **fields}) + "\n")

        record(type="start", firmware=args.version, duration_s=args.duration, interval_s=args.interval,
               history_routes=history_routes, history_series=args.history_series, snapshot_routes=snapshot_routes)
        while True:
            status_started = time.monotonic()
            elapsed = status_started - started
            try:
                status = read_status(get, url)
                status_read_ms = round((time.monotonic() - status_started) * 1000)
                identity = status.get("cube_id")
                if not isinstance(identity, str) or not identity or identity != identity.strip():
                    record(type="aborted", elapsed_s=round(elapsed, 2), reason="invalid_controller_identity")
                    return 2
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
                boot_session_id = status.get("boot_session_id")
                if "boot_session_id" in status and (not isinstance(boot_session_id, str) or
                        len(boot_session_id) != 16 or
                        any(char not in "0123456789abcdef" for char in boot_session_id)):
                    record(type="aborted", elapsed_s=round(elapsed, 2), reason="invalid_boot_session")
                    return 2
                if expected_equipment_revision is None:
                    expected_equipment_revision = equipment_revision
                    expected_elf_sha256 = elf_sha256
                    expected_boot_session_id = boot_session_id
                elif equipment_revision != expected_equipment_revision:
                    record(type="aborted", elapsed_s=round(elapsed, 2), reason="equipment_revision_changed",
                           expected_revision=expected_equipment_revision, equipment_revision=equipment_revision)
                    return 2
                if elf_sha256 != expected_elf_sha256:
                    record(type="aborted", elapsed_s=round(elapsed, 2), reason="firmware_build_changed")
                    return 2
                if boot_session_id != expected_boot_session_id:
                    record(type="aborted", elapsed_s=round(elapsed, 2), reason="boot_session_changed")
                    return 2
                uptime = status["uptime_s"]
                if type(uptime) is not int or uptime < 0:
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
                record(type="sample", elapsed_s=round(elapsed, 2), uptime_s=uptime, read_ms=status_read_ms,
                       cube_id=identity,
                       equipment_revision=equipment_revision,
                       firmware_elf_sha256=elf_sha256,
                       boot_session_id=boot_session_id,
                       healthy=status["healthy"], warning=status["warning"],
                       reset_reason=status.get("reset_reason"), free_heap=status.get("free_heap"),
                       minimum_free_heap=status.get("minimum_free_heap"),
                       minimum_free_loop_stack=status.get("minimum_free_loop_stack"),
                       largest_free_heap_block=status.get("largest_free_heap_block"),
                       free_psram=status.get("free_psram"),
                       minimum_free_psram=status.get("minimum_free_psram"),
                       largest_free_psram_block=status.get("largest_free_psram_block"),
                       loop_timing=status.get("loop_timing"),
                       timed_digital_cutoff=cutoff_timing(status.get("timed_digital_cutoff")),
                       mqtt_last_connect_ms=mqtt_status.get("last_connect_ms"),
                       mqtt_max_connect_ms=mqtt_status.get("max_connect_ms"),
                       mqtt_last_service_us=mqtt_status.get("last_service_us"),
                       mqtt_max_service_us=mqtt_status.get("max_service_us"),
                       mqtt_telemetry_timing=mqtt_telemetry_timing(mqtt_status.get("telemetry_timing")),
                       mqtt_telemetry_counts=mqtt_telemetry_counts(mqtt_status),
                       status_http_timing=http_timing(status.get("status_http_timing")),
                       control_http_timing=http_timing(status.get("control_http_timing"), CONTROL_COUNT_FIELDS),
                       history_http_timing=route_timings(status.get("history_http_timing"), HISTORY_ROUTES),
                       preview_http_timing=route_timings(status.get("preview_http_timing"), PREVIEW_ROUTES),
                       snapshot_http_timing=route_timings(status.get("snapshot_http_timing"), SNAPSHOT_ROUTES),
                       valid_sensor_count=sum(any(signal["valid"] for signal in device["signals"])
                                              for device in status["devices"]))
            except (OSError, HTTPException, ValueError, KeyError, TypeError) as error:
                failures += 1
                if isinstance(error, HTTPError):
                    error.close()
                reason = str(error) if isinstance(error, ResponseBodyError) else type(error).__name__
                record(type="error", elapsed_s=round(elapsed, 2), reason=reason)
                if samples == 0:
                    record(type="aborted", elapsed_s=round(elapsed, 2), reason="initial_status_unavailable")
                    return 2
            else:
                workload_started = time.monotonic()
                workload_elapsed = workload_started - started
                if (workload and status["healthy"] is True and not restarts_or_stalls and
                        next_workload_at <= workload_elapsed < args.duration):
                    kind, route, path = workload[workload_index % len(workload)]
                    workload_index += 1
                    next_workload_at = workload_elapsed + args.interval
                    outcome = probe_workload(get, base_url + path)
                    read_ms = round((time.monotonic() - workload_started) * 1000)
                    failures += int("error" in outcome)
                    record(type=kind, elapsed_s=round(workload_elapsed, 2), route=route, read_ms=read_ms, **outcome)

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
