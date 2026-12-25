"""Record a paused GROVA bench controller without changing its configuration."""

import argparse
import hashlib
import json
import math
import re
import socket
import time
import zlib
from collections import Counter, deque
from contextlib import contextmanager
from datetime import datetime, timezone
from http.client import HTTPException, IncompleteRead, RemoteDisconnected
from pathlib import Path
from statistics import median
from urllib.error import HTTPError, URLError
from urllib.parse import urlencode, urlsplit
from urllib.request import HTTPRedirectHandler, Request, build_opener


STATUS_PATH = "/api/v1/status"
LOOP_STAGES = ("wifi_ota", "sensors", "clock", "display_input", "web", "serial", "mqtt", "control")
OTA_SLOTS = ("ota_0", "ota_1")
SHA256_HEX = re.compile(r"[0-9a-fA-F]{64}")
BOOT_SESSION_HEX = re.compile(r"[0-9a-f]{16}")
HISTORY_PATHS = {
    "live": "/api/v1/history",
    "daily": "/api/v1/history/daily",
    "weekly": "/api/v1/history/weekly",
    "monthly": "/api/v1/history/monthly",
    "summary": "/api/v1/history/summary",
    "sensor_series": "/api/v1/history",
}
HISTORY_ROUTES = tuple(HISTORY_PATHS)
PREVIEW_ROUTES = ("automation_saved", "automation_draft", "profile_bindings", "profile_import", "climate_score", "restore", "sensor_redundancy", "history_recipe")
SNAPSHOT_PATHS = {
    "events": "/api/v1/events",
    "signals": "/api/v1/signals",
    "equipment_configuration": "/api/v1/configuration",
    "virtual_sensor_configuration": "/api/v1/virtual-sensors/configuration",
    "dashboard_layout": "/api/v1/dashboard/layout",
    "memory_blocks": "/api/v1/diagnostics/memory",
}
SNAPSHOT_ROUTES = tuple(SNAPSHOT_PATHS)
HTTP_WORKLOAD_ROUTES = ("status", *(f"history/{route}" for route in HISTORY_ROUTES),
                        *(f"snapshot/{route}" for route in SNAPSHOT_ROUTES))
HTTP_PREVIEW_ROUTES = tuple(f"preview/{route}" for route in PREVIEW_ROUTES)
HTTP_REPORT_ROUTES = (*HTTP_WORKLOAD_ROUTES, *HTTP_PREVIEW_ROUTES)
HTTP_CLIENT_PEAK_FIELDS = {
    "read_ms": ("timed_reads", "status_read_peak_ms", "read_peaks_ms"),
    "read_bytes": ("sized_reads", "status_response_peak_bytes", "response_peaks_bytes"),
}
HTTP_PEAK_METRICS = ("build_us", "send_us", "bytes", *HTTP_CLIENT_PEAK_FIELDS)
TIMING_PEAK_FIELDS = ("max_build_us", "max_send_us", "max_bytes")
HTTP_TIMING_FIELDS = ("last_build_us", "last_send_us", "last_bytes", *TIMING_PEAK_FIELDS)
HTTP_COUNT_FIELDS = ("response_count", "unavailable_count")
ROUTE_SEND_FIELDS = ("response_count", "send_failure_count")
STATUS_SEND_FAILURE_FIELD = "status_http_send_failures"
CONTROL_COUNT_FIELDS = ("response_count", "fallback_count")
MQTT_TELEMETRY_REQUIRED_FIELDS = ("last_build_us", "max_build_us", "last_bytes", "max_bytes")
MQTT_TELEMETRY_COUNT_FIELDS = ("telemetry_build_failures", "telemetry_oversize_skips",
                               "telemetry_publish_failures")
MQTT_VIRTUAL_TELEMETRY_COUNT_FIELDS = ("build_failures", "oversize_skips", "publish_failures")
MQTT_COMPACT_STATUS_COUNT = "telemetry_compact_published_count"
MQTT_PUBLISH_METRICS = {
    "status": ("telemetry_published_count", "mqtt_telemetry"),
    "virtual": ("virtual_telemetry_published_count", "mqtt_virtual_telemetry"),
}
MQTT_LOOKUP_FIELDS = ("last_broker_lookup_ms", "max_broker_lookup_ms", "broker_lookup_failures")
MQTT_TCP_FIELDS = ("last_tcp_connect_ms", "max_tcp_connect_ms", "tcp_connect_failures",
                   "minimum_free_mqtt_connect_stack")
MQTT_TCP_FLAGS = ("tcp_connect_pending", "broker_handshake_pending")
MQTT_TLS_FIELDS = ("last_tls_handshake_ms", "max_tls_handshake_ms", "tls_failures")
MQTT_WORKER_LIMITS = (
    ("--max-mqtt-tls-handshake-ms", "mqtt_tls_handshake_peak_since_boot_ms", "MILLISECONDS",
     "Cap the observed private-CA TLS handshake peak"),
    ("--max-mqtt-tcp-connect-ms", "mqtt_tcp_connect_peak_since_boot_ms", "MILLISECONDS",
     "Cap the observed MQTT TCP dial peak"),
    ("--max-mqtt-handshake-ms", "mqtt_connect_peak_since_boot_ms", "MILLISECONDS",
     "Cap the observed MQTT broker handshake peak"),
    ("--min-mqtt-connect-stack-bytes", "minimum_free_mqtt_connect_stack_bytes", "BYTES",
     "Require a minimum free MQTT connection worker stack margin"),
)
MQTT_SERVICE_COUNT_FIELDS = ("receive_budget_disconnects",)
MQTT_RECEIVE_FRAME_COUNT_FIELDS = ("receive_frame_disconnects",)
MQTT_TRANSPORT_COUNT_FIELDS = ("transport_write_failures",)
CUTOFF_TIMING_FIELDS = ("deadline_count", "last_lag_us", "max_lag_us")
I2C_SCAN_COUNTERS = ("completed_count", "scope_failure_count", "transport_failure_count")
I2C_MUX_STATES = ("unknown", "absent", "isolation_required", "available")
UINT32_MAX = (1 << 32) - 1
WORKLOAD_MIN_INTERVAL_S = 5
SUMMARY_WINDOW_MINUTES = 15
WORKLOAD_MAX_BODY = 1024 * 1024
FOUNDER_PROFILE = "grova_founder_s3"
EQUIPMENT_EXPORT_MAX = 16 * 1024
STATUS_MAX_BODY = 1024 * 1024
HTTP_BODY_DEADLINE_S = 10
FOUNDER_ANALOG_OUTPUT_IDS = frozenset(("0_10V_OUT_1", "0_10V_OUT_2"))
FOUNDER_AUX_OUTPUT_IDS = FOUNDER_ANALOG_OUTPUT_IDS | {"OUT12_1", "OUT5_1", "OUT12_2"}
FOUNDER_OUTPUT_IDS = FOUNDER_AUX_OUTPUT_IDS | {"FAN1", "FAN2"}
FOUNDER_EQUIPMENT_IDS = frozenset(f"dev{slot}" for slot in range(1, 6))
FOUNDER_PWM_PORTS = 2
FOUNDER_EQUIPMENT_SLOTS = len(FOUNDER_EQUIPMENT_IDS) + FOUNDER_PWM_PORTS
FOUNDER_RULES_PER_SLOT = 6
MEMORY_FLOORS = {
    "heap_low_water": "heap_low_water_min_bytes",
    "largest_heap_block": "largest_free_block_min_bytes",
    "loop_stack_low_water": "loop_stack_low_water_min_bytes",
    "psram_low_water": "psram_low_water_min_bytes",
    "largest_psram_block": "largest_free_psram_block_min_bytes",
}
MEMORY_SAMPLE_MINIMUMS = {
    "free_heap": "free_heap_min_bytes",
    "minimum_free_heap": "heap_low_water_min_bytes",
    "minimum_free_loop_stack": "loop_stack_low_water_min_bytes",
    "largest_free_heap_block": "largest_free_block_min_bytes",
    "free_psram": "free_psram_min_bytes",
    "minimum_free_psram": "psram_low_water_min_bytes",
    "largest_free_psram_block": "largest_free_psram_block_min_bytes",
}
MEMORY_CHANGE_FIELDS = ("free_heap", "largest_free_heap_block", "free_psram", "largest_free_psram_block")
INVENTORY_MINIMUMS = {
    "valid_sensor_count": "valid_sensors_min",
    "configured_equipment_count": "configured_equipment_min",
    "automatic_rule_count": "automatic_rules_min",
}
INVENTORY_OPTIONS = {
    "min_valid_sensors": "valid_sensor_count",
    "min_configured_equipment": "configured_equipment_count",
    "min_automatic_rules": "automatic_rule_count",
}
SAMPLE_MINIMUMS = {**MEMORY_SAMPLE_MINIMUMS, **INVENTORY_MINIMUMS}


class NoRedirect(HTTPRedirectHandler):
    def redirect_request(self, req, fp, code, msg, headers, newurl):
        return None


class ResponseBodyError(ValueError):
    def __init__(self, reason, **measurements):
        super().__init__(reason)
        self.measurements = measurements


def bounded_chunks(response, max_bytes, started):
    header = response.headers.get("Content-Length")
    advertised_size = int(header) if header is not None else None
    if advertised_size is not None and advertised_size > max_bytes:
        raise ResponseBodyError("body_limit")
    size = 0
    def interrupted(reason, **extra):
        details = {"body_read_interrupted": True, "received_bytes": size, **extra}
        if advertised_size is not None and advertised_size >= 0:
            details["advertised_bytes"] = advertised_size
        return ResponseBodyError(reason, **details)

    while True:
        try:
            chunk = response.read1(16384)
        except (OSError, HTTPException) as error:
            if isinstance(error, IncompleteRead):
                size += len(error.partial)
            raise interrupted(type(error).__name__, **transport_evidence(error)) from error
        size += len(chunk)
        if size > max_bytes:
            raise ResponseBodyError("body_limit")
        if time.monotonic() - started >= HTTP_BODY_DEADLINE_S:
            raise interrupted("body_deadline")
        if not chunk:
            break
        yield chunk
    if advertised_size is not None and size != advertised_size:
        raise ResponseBodyError("body_length", advertised_bytes=advertised_size, received_bytes=size)


def unique_bench_fields(pairs):
    fields = {}
    for key, value in pairs:
        if key in fields:
            raise ValueError("Duplicate field in bench JSON")
        fields[key] = value
    return fields


def parse_controller_json(text):
    def finite_number(text):
        value = float(text)
        if not math.isfinite(value):
            raise ValueError("Non-finite number in bench JSON")
        return value

    try:
        return json.loads(text, object_pairs_hook=unique_bench_fields,
                          parse_float=finite_number, parse_constant=finite_number)
    except RecursionError as error:
        raise ValueError("Bench data exceeds JSON nesting limit") from error


def decode_status_body(wire):
    decoder = zlib.decompressobj()
    try:
        body = decoder.decompress(wire, STATUS_MAX_BODY + 1)
    except zlib.error as error:
        raise ResponseBodyError("status_deflate") from error
    if len(body) > STATUS_MAX_BODY or decoder.unconsumed_tail:
        raise ResponseBodyError("body_limit")
    if not decoder.eof or decoder.unused_data:
        raise ResponseBodyError("status_deflate")
    return body


ENCODING_OUTCOMES = ("compressed", "input_limit", "workspace_unavailable", "buffer_unavailable",
                     "codec_error", "deadline", "wire_limit")


def encoding_evidence(headers):
    outcome = headers.get("X-GROVA-Status-Encoding")
    duration = headers.get("X-GROVA-Encode-Us", "")
    if outcome in ENCODING_OUTCOMES and re.fullmatch(r"[0-9]{1,10}", duration) and int(duration) <= UINT32_MAX:
        return {"encode_outcome": outcome, "encode_us": int(duration)}
    return {}


TRANSPORT_ERRORS = {
    TimeoutError: "timeout",
    ConnectionRefusedError: "connection_refused",
    RemoteDisconnected: "remote_disconnected",
    ConnectionResetError: "connection_reset",
    ConnectionAbortedError: "connection_aborted",
    BrokenPipeError: "broken_pipe",
    socket.gaierror: "name_resolution",
}


def transport_evidence(error):
    cause = error.reason if isinstance(error, URLError) else error
    for error_type, label in TRANSPORT_ERRORS.items():
        if isinstance(cause, error_type):
            return {"transport_error": label}
    return {}


def read_status(get, url, deflate=False, response_evidence=None):
    started = time.monotonic()
    request = Request(url + "?compression=deflate", headers={"Accept-Encoding": "deflate"}) if deflate else url
    with get(request, timeout=5) as response:
        if response_evidence is not None:
            response_evidence['status'] = response.status
        if response.status != 200:
            raise HTTPError(url, response.status, "Unexpected status", response.headers, None)
        encoding = response.headers.get("Content-Encoding", "identity").strip().lower()
        evidence = encoding_evidence(response.headers) if deflate else {}
        try:
            wire = b"".join(bounded_chunks(response, STATUS_MAX_BODY, started))
            if encoding != ("deflate" if deflate else "identity"):
                raise ResponseBodyError("status_encoding", received_bytes=len(wire))
            body = decode_status_body(wire) if deflate else wire
        except ResponseBodyError as error:
            error.measurements.update(evidence)
            raise
        status = parse_controller_json(body.decode("utf-8"))
    if not isinstance(status, dict):
        raise ValueError("Expected a status object")
    if type(status.get("healthy")) is not bool or not isinstance(status.get("warning"), str):
        raise ValueError("Expected controller health and warning")
    return status, len(wire), len(body), evidence


def equipment_digest(backup, revision, firmware_version):
    if (not isinstance(backup, dict) or backup.get("format") != "grova-core-equipment" or
            type(backup.get("version")) is not int or backup["version"] != 1 or
            backup.get("hardware_profile") != FOUNDER_PROFILE or
            backup.get("firmware_version") != firmware_version):
        raise ValueError("Expected the equipment export for the reported Founder build")
    configuration = backup.get("configuration")
    if (not isinstance(configuration, dict) or
            not isinstance(configuration.get("equipment"), list) or
            not isinstance(configuration.get("fan_ports"), list)):
        raise ValueError("Equipment export has no valid configuration payload")
    reported_revision = configuration.get("revision")
    if type(reported_revision) is not int or reported_revision != revision:
        raise ValueError("Equipment export revision does not match status")
    return json_digest(configuration)


def json_digest(document):
    canonical = json.dumps(document, sort_keys=True, separators=(",", ":"), allow_nan=False)
    return hashlib.sha256(canonical.encode("utf-8")).hexdigest()


MEMORY_REGIONS = ("internal_8bit", "psram_8bit")


def memory_regions(document):
    if not isinstance(document, dict) or type(document.get("version")) is not int or document["version"] != 1:
        raise ValueError("Expected memory snapshot v1")
    regions = {}
    for name in MEMORY_REGIONS:
        region = document.get(name)
        if not isinstance(region, dict):
            raise ValueError("Missing memory region")
        values = uint32_fields(region, ("free_bytes", "largest_block_bytes", "free_blocks"))
        if len(values) != 3 or values["largest_block_bytes"] > values["free_bytes"]:
            raise ValueError("Invalid memory block measurements")
        regions[name] = values
    return regions


HISTORY_ALLOCATIONS = ("sample_ages_bytes", "daily_bytes", "weekly_bytes", "monthly_bytes")


def history_storage(value):
    fields = (*HISTORY_ALLOCATIONS, "psram_budget_bytes", "live_ring_bytes")
    sizes = uint32_fields(value, fields)
    if (len(sizes) != len(fields) or not sizes["live_ring_bytes"] or not sizes["psram_budget_bytes"] or
            sum(sizes[key] for key in HISTORY_ALLOCATIONS) > sizes["psram_budget_bytes"]):
        raise ValueError("Invalid fixed history storage measurements")
    return sizes


def sensor_series_evidence(raw, fixture):
    cube, boot, source, signal = fixture
    data = parse_controller_json(raw.decode("utf-8"))
    if (not isinstance(cube, str) or not cube or not isinstance(boot, str) or not BOOT_SESSION_HEX.fullmatch(boot) or
            not isinstance(data, dict) or data.get("capture") != {"cube_id": cube, "boot_session_id": boot}):
        raise ValueError("sensor_series_identity")
    rows, samples = data.get("series"), data.get("samples")
    if (not isinstance(rows, list) or len(rows) != 1 or not isinstance(rows[0], dict) or
            (rows[0].get("source"), rows[0].get("signal"), rows[0].get("kind")) != (source, signal, "sensor") or
            not isinstance(samples, list) or not 0 < len(samples) <= 120):
        raise ValueError("sensor_series_selection")
    values, ages = rows[0].get("values"), rows[0].get("sample_age_ms")
    if (not isinstance(values, list) or not isinstance(ages, list) or len(values) != len(samples) or len(ages) != len(samples)):
        raise ValueError("sensor_series_shape")
    observed = []
    previous = None
    for stamp, value, age in zip(samples, values, ages):
        tick = stamp.get("uptime_ms") if isinstance(stamp, dict) else None
        if (type(tick) is not int or not 0 <= tick <= UINT32_MAX or
                (previous is not None and not 0 < ((tick - previous) & UINT32_MAX) < 2**31)):
            raise ValueError("sensor_series_timeline")
        previous = tick
        if value is None and age is None:
            continue
        if type(value) not in (int, float) or not -3.4028235e38 <= value <= 3.4028235e38 or type(age) is not int or not 0 <= age < 10000:
            raise ValueError("sensor_series_sample")
        observed.append(age)
    if not observed:
        raise ValueError("sensor_series_no_observations")
    return {"capture_count": len(samples), "measured_samples": len(observed), "max_age_ms": max(observed)}


def probe_workload(get, url, *, equipment_fixture=None, measure_memory=False, sensor_fixture=None):
    status = None
    started = time.monotonic()
    try:
        with get(url, timeout=5) as response:
            status = response.status
            if status != 200:
                return {"status": status, "error": "http_status"}
            if sensor_fixture is not None:
                raw = b"".join(bounded_chunks(response, 24 * 1024, started))
                try:
                    evidence = sensor_series_evidence(raw, sensor_fixture)
                except ValueError as error:
                    reason = str(error)
                    return {"status": status, "error": reason if reason.startswith("sensor_series_") else "sensor_series_json"}
                return {"status": status, "bytes": len(raw), "sensor_series": evidence}
            if measure_memory:
                raw = b"".join(bounded_chunks(response, 512, started))
                try:
                    document = parse_controller_json(raw.decode("utf-8"))
                    regions = memory_regions(document)
                    evidence = {"memory_regions": regions}
                    if "history_storage" in document:
                        evidence["history_storage"] = history_storage(document["history_storage"])
                except ValueError:
                    return {"status": status, "error": "invalid_memory_snapshot"}
                return {"status": status, "bytes": len(raw), **evidence}
            if equipment_fixture is not None:
                revision, version, expected = equipment_fixture
                raw = b"".join(bounded_chunks(response, EQUIPMENT_EXPORT_MAX, started))
                try:
                    digest = equipment_digest(parse_controller_json(raw.decode("utf-8")), revision, version)
                except ValueError:
                    return {"status": status, "error": "invalid_equipment_export"}
                result = {"status": status, "bytes": len(raw), "equipment_sha256": digest}
                if digest != expected:
                    result["error"] = "equipment_digest_mismatch"
                return result
            size = sum(len(chunk) for chunk in bounded_chunks(response, WORKLOAD_MAX_BODY, started))
            if size == 0:
                return {"status": status, "error": "empty_body"}
            return {"status": status, "bytes": size}
    except HTTPError as error:
        error.close()
        return {"status": error.code, "error": "http_status"}
    except ResponseBodyError as error:
        return {"status": status, "error": str(error), **error.measurements}
    except (OSError, HTTPException, ValueError) as error:
        return {"status": status, "error": type(error).__name__, **transport_evidence(error)}


def uint32_fields(row, fields):
    if not isinstance(row, dict):
        return {}
    values = {field: row.get(field) for field in fields}
    return {field: value for field, value in values.items()
            if type(value) is int and 0 <= value <= UINT32_MAX}


DASHBOARD_COUNTS = ("completed", "timeouts", "errors", "busy")
DASHBOARD_FIELDS = DASHBOARD_COUNTS + ("active", "max_elapsed_ms", "max_step_us")


def dashboard_timing(row):
    timing = uint32_fields(row, DASHBOARD_FIELDS)
    if len(timing) == len(DASHBOARD_FIELDS) and timing["active"] <= 2:
        return timing
    return None


HTTP_INPUT_COUNTS = ("complete", "rejected", "idle", "timeouts", "disconnected", "errors")
HTTP_INPUT_PEAKS = ("active", "max_active", "max_elapsed_ms", "max_step_us")
HTTP_INPUT_FIELDS = HTTP_INPUT_COUNTS + HTTP_INPUT_PEAKS + ("slots", "external_slots")


def http_input_timing(row):
    timing = uint32_fields(row, HTTP_INPUT_FIELDS)
    if (len(timing) != len(HTTP_INPUT_FIELDS) or timing["external_slots"] > timing["slots"]
            or not timing["active"] <= timing["max_active"] <= timing["slots"] <= 2):
        return None
    return timing


def status_write_failure(row):
    fields = uint32_fields(row, ("requested_bytes", "accepted_bytes"))
    if len(fields) != 2 or fields["accepted_bytes"] >= fields["requested_bytes"]:
        return None
    reason = row.get("reason")
    if reason not in ("no_socket", "deadline", "zero_write", "socket_error"):
        return None
    failure = {"reason": reason, **fields}
    if row.get("phase") in ("header", "body"):
        failure["phase"] = row["phase"]
    return failure


def wifi_rssi(value):
    return value if type(value) is int and -127 <= value < 0 else None


def compare_last_write(summary, before, after, short_reads, advertised):
    # A status document describes writes completed before its own response.
    old = uint32_fields(before.get("status_http_timing"), ("response_count",))
    last = uint32_fields(after.get("status_http_timing"), ("response_count", "last_status", "last_bytes", "last_send_us"))
    if (not old or len(last) != 4 or last["response_count"] == UINT32_MAX or last["last_status"] != 200 or
            last["response_count"] - old["response_count"] != short_reads + 1 or not last["last_bytes"]):
        return
    if advertised is not None:
        if type(advertised) is not int or last["last_bytes"] != advertised:
            return
        summary["confirmed_lengths"] += 1
    elapsed = last["last_send_us"]
    summary["matched_windows"] += 1
    summary["at_least_250_ms"] += elapsed >= 250_000
    for key, combine in (("min_last_send_us", min), ("max_last_send_us", max)):
        summary[key] = elapsed if summary[key] is None else combine(summary[key], elapsed)


def compare_short_body(counts, before, after, advertised, received):
    detail = status_write_failure(after.get("last_status_write_failure"))
    if (type(advertised) is not int or type(received) is not int or not 0 <= received < advertised or
            not detail or detail.get("phase") != "body" or detail["requested_bytes"] != advertised):
        return
    # The sticky failure detail survives other successful clients. Count an exclusive
    # window separately only when the response counters also exclude intervening requests.
    old = uint32_fields(before.get("status_http_timing"), ("response_count",))
    new = uint32_fields(after.get("status_http_timing"), ("response_count",))
    exclusive = (old and new and new["response_count"] < UINT32_MAX and new["response_count"] - old["response_count"] == 2)
    group = counts["exclusive" if exclusive else "shared_or_unknown"]
    group["equal" if detail["accepted_bytes"] == received else "different"] += 1


def same_controller_boot(before, after):
    if before is None:
        return False
    boot = after.get("boot_session_id")
    cube = after.get("cube_id")
    return (isinstance(boot, str) and BOOT_SESSION_HEX.fullmatch(boot) is not None and
            before.get("boot_session_id") == boot and isinstance(cube, str) and bool(cube) and
            before.get("cube_id") == cube)


def status_failure_delta(before, after):
    if not same_controller_boot(before, after):
        return None
    first, last = before.get(STATUS_SEND_FAILURE_FIELD), after.get(STATUS_SEND_FAILURE_FIELD)
    if type(first) is int and type(last) is int and 0 <= first <= last < UINT32_MAX:
        return last - first
    return None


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


def control_http_timing(row):
    timing = http_timing(row, CONTROL_COUNT_FIELDS)
    if timing is not None and "response_count" in timing:
        failures = uint32_fields(row, ("send_failure_count",)).get("send_failure_count")
        if failures is not None and failures <= timing["response_count"]:
            timing["send_failure_count"] = failures
    return timing


HISTORY_OMISSION_FIELDS = {
    "live": "omitted_samples_total", "daily": "daily_omitted_samples_total",
    "weekly": "weekly_omitted_samples_total", "monthly": "monthly_omitted_samples_total",
}


def history_capture_timing(row):
    timing = uint32_fields(row, ("capture_count", "last_capture_us", "max_capture_us"))
    if len(timing) == 3 and timing["capture_count"] and timing["last_capture_us"] <= timing["max_capture_us"]:
        omissions = uint32_fields(row, ("last_omitted_samples", "omitted_samples_total"))
        if len(omissions) == 2 and omissions["last_omitted_samples"] <= omissions["omitted_samples_total"]:
            timing.update(omissions)
        if type(row.get("sample_ages_retained")) is bool:
            timing["sample_ages_retained"] = row["sample_ages_retained"]
        timing.update(uint32_fields(row, (HISTORY_OMISSION_FIELDS[tier] for tier in ("daily", "weekly", "monthly"))))
        return timing
    return None


def route_timings(value, routes):
    if not isinstance(value, dict):
        return {}
    timings = {}
    for route in routes:
        raw = value.get(route)
        timing = http_timing(raw)
        if timing is not None:
            failures = uint32_fields(raw, ("send_failure_count",)).get("send_failure_count")
            responses = timing.get("response_count")
            if failures is not None and responses is not None and failures <= responses:
                timing["send_failure_count"] = failures
            timings[route] = timing
    return timings


def untouched_http_routes(status, history_routes, snapshot_routes):
    if status.get("http_route_counts_omit_zero") is not True:
        return None
    untouched = {}
    if "status_http_timing" not in status:
        untouched["status"] = True
    for group, routes in (("history", history_routes), ("preview", PREVIEW_ROUTES), ("snapshot", snapshot_routes)):
        timings = status.get(f"{group}_http_timing", {})
        if isinstance(timings, dict):
            missing = [route for route in routes if route not in timings]
            if missing:
                untouched[group] = missing
    return untouched or None


def workload_send_counts(sample, group, route):
    raw = sample.get(f"{group}_http_timing", {})
    untouched = sample.get("untouched_http_routes")
    if isinstance(raw, dict) and route not in raw and isinstance(untouched, dict):
        routes = untouched.get(group)
        if isinstance(routes, list) and route in routes:
            return 0, 0
    timing = route_timings(raw, (route,)).get(route, {})
    if "send_failure_count" in timing:
        return timing["response_count"], timing["send_failure_count"]
    return None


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


def mqtt_virtual_telemetry(mqtt_status):
    row = mqtt_status.get("virtual_telemetry_timing")
    if "virtual_telemetry_timing" not in mqtt_status:
        # With the explicit success counter, omitted timing means no build has been attempted.
        baseline = uint32_fields(mqtt_status, ("virtual_telemetry_published_count",))
        if baseline.get("virtual_telemetry_published_count") == 0:
            return dict.fromkeys(MQTT_VIRTUAL_TELEMETRY_COUNT_FIELDS, 0)
    timing = mqtt_telemetry_timing(row)
    counts = uint32_fields(row, MQTT_VIRTUAL_TELEMETRY_COUNT_FIELDS)
    return ((timing or {}) | counts) or None


def cutoff_timing(row):
    timing = uint32_fields(row, CUTOFF_TIMING_FIELDS)
    if (len(timing) == len(CUTOFF_TIMING_FIELDS) and timing["last_lag_us"] <= timing["max_lag_us"] and
            (timing["deadline_count"] > 0 or timing["max_lag_us"] == 0)):
        return timing
    return None


def i2c_root_scan(row):
    counts = uint32_fields(row, I2C_SCAN_COUNTERS)
    if len(counts) != len(I2C_SCAN_COUNTERS):
        return None
    state = row.get("mux_state")
    age = uint32_fields(row, ("inventory_age_ms",)).get("inventory_age_ms")
    if state not in I2C_MUX_STATES or (counts["completed_count"] and age is None):
        return None
    return {**counts, "mux_state": state, "inventory_age_ms": age}


def sensor_stop_evidence(status, required_sources):
    # Keep the triggering observation separate from accepted samples. Only
    # retain diagnostics for pinned sources, never the full controller reply.
    sources = {}
    for source in required_sources:
        matches = [device for device in status["devices"] if device.get("source") == source]
        row = {"matches": len(matches)}
        if len(matches) == 1:
            device = matches[0]
            row.update(uint32_fields(device, ("age_ms",)))
            if type(device.get("ready")) is bool:
                row["ready"] = device["ready"]
            row["signals"] = len(device["signals"])
            row["valid_signals"] = sum(signal["valid"] is True for signal in device["signals"])
        sources[source] = row
    return {"required_sources": sources, "i2c_root_scan": i2c_root_scan(status.get("i2c_root_scan")),
            **uint32_fields(status, ("uptime_s",))}


def sensor_abort_report(last, recorded_sources):
    """Keep diagnostics from the rejected observation out of the accepted sample series."""
    result = {}
    reason = last.get("reason")
    if reason == "inventory_below_requirement":
        result["abort_valid_sensor_count"] = last.get("valid_sensor_count")
    elif reason == "required_sensor_source_unavailable":
        missing = last.get("missing_sensor_sources")
        if (not isinstance(missing, list) or not missing or any(name not in recorded_sources for name in missing)
                or len(set(missing)) != len(missing)):
            raise ValueError("Invalid missing sensor list at abort")
        result["abort_missing_sources"] = missing
    else:
        return result
    if "sensor_stop" not in last:
        return result  # Earlier recorders did not retain the triggering observation.
    stop = last["sensor_stop"]
    if (not isinstance(stop, dict) or stop.keys() - {"required_sources", "uptime_s", "i2c_root_scan"}
            or "uptime_s" in stop and not uint32_fields(stop, ("uptime_s",))):
        raise ValueError("Invalid sensor stop diagnostics")
    scan = stop.get("i2c_root_scan")
    if "i2c_root_scan" not in stop or scan is not None and i2c_root_scan(scan) != scan:
        raise ValueError("Invalid sensor stop scan")
    sources = stop.get("required_sources")
    if not isinstance(sources, dict) or sources.keys() != set(recorded_sources):
        raise ValueError("Sensor stop does not cover the required sources")
    valid = 0
    for source, row in sources.items():
        matches = uint32_fields(row, ("matches",)).get("matches")
        if matches is None or matches != 1 and len(row) != 1:
            raise ValueError("Invalid sensor match count at abort")
        if matches > 1:
            continue  # No individual signal counts for duplicate identities.
        if matches == 1:
            counts = uint32_fields(row, ("signals", "valid_signals", "age_ms"))
            if (row.keys() - {"matches", "signals", "valid_signals", "age_ms", "ready"}
                    or "ready" in row and type(row["ready"]) is not bool
                    or "age_ms" in row and "age_ms" not in counts
                    or "signals" not in counts or "valid_signals" not in counts
                    or counts["valid_signals"] > counts["signals"]):
                raise ValueError("Invalid sensor readings at abort")
        available = matches == 1 and row["valid_signals"] > 0
        valid += int(available)
        if "abort_missing_sources" in result and available == (source in result["abort_missing_sources"]):
            raise ValueError("Sensor stop contradicts missing sources")
    count = result.get("abort_valid_sensor_count")
    if "abort_valid_sensor_count" in result and (type(count) is not int or count < valid):
        raise ValueError("Sensor stop contradicts the inventory count")
    return {**result, "sensor_stop": stop}


def update_timing_peaks(peaks, timing):
    for field in TIMING_PEAK_FIELDS:
        if field in timing:
            peaks[field] = max(peaks.get(field, 0), timing[field])


class CountWindow:
    def __init__(self, fields=HTTP_COUNT_FIELDS, *, saturating_fields=None):
        self.fields = fields
        self.saturating_fields = fields if saturating_fields is None else saturating_fields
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
        if self.samples > 1 and not self.decreased and all(self.last[field] != UINT32_MAX for field in self.saturating_fields):
            delta = {field: self.last[field] - self.first[field] for field in self.fields}
        return {"first": self.first, "last": self.last, "samples": self.samples,
                "decreased": self.decreased, "delta": delta}


class HttpWindow:
    def __init__(self, counters, peaks):
        self.counts = CountWindow(counters)
        self.peak_fields = peaks
        self.peaks = {}

    def record(self, timing):
        if timing is not None:
            self.counts.record(timing)
            for key in self.peak_fields:
                self.peaks[key] = max(self.peaks.get(key, 0), timing[key])

    def summarize(self, same_boot):
        window = self.counts.summarize()
        if window:
            window.update(peaks=self.peaks, same_boot=same_boot)
            if not same_boot:
                window["delta"] = None
        return window


class PairedStatusTiming:
    def __init__(self, interval):
        self.max_gap = 1.5 * interval
        self.first = None
        self.pairs = self.skipped = self.faster = self.equal = self.slower = self.total = 0
        self.minimum = self.maximum = None

    def record(self, expected, row):
        elapsed = row.get("elapsed_s")
        latency = row.get("read_ms")
        boot = row.get("boot_session_id")
        eligible = (row["type"] == "sample" and row.get("content_encoding") == expected and
                    type(latency) is int and latency >= 0 and type(elapsed) in (int, float) and
                    0 <= elapsed < math.inf and isinstance(boot, str) and BOOT_SESSION_HEX.fullmatch(boot))
        if expected == "identity":
            self.first = (elapsed, latency, boot) if eligible else None
            return
        if eligible and self.first and self.first[2] == boot and 0 < elapsed - self.first[0] <= self.max_gap:
            delta = latency - self.first[1]
            self.pairs += 1
            self.total += delta
            self.minimum = delta if self.minimum is None else min(self.minimum, delta)
            self.maximum = delta if self.maximum is None else max(self.maximum, delta)
            self.faster += delta < 0
            self.equal += delta == 0
            self.slower += delta > 0
        else:
            self.skipped += 1
        self.first = None

    def result(self, attempts):
        return {"compared": self.pairs, "skipped": self.skipped, "unpaired_final_attempt": bool(attempts % 2),
                "deflate_faster": self.faster, "equal": self.equal, "deflate_slower": self.slower,
                "deflate_minus_identity_ms": {"min": self.minimum, "max": self.maximum,
                                              "mean": round(self.total / self.pairs, 2) if self.pairs else None}}


class GapWindow:
    def __init__(self):
        self.last = self.samples = 0
        self.widest = (0, 0)
        self.valid = True

    def record(self, elapsed):
        if type(elapsed) not in (int, float) or not self.last <= elapsed < math.inf:
            self.valid = False
            return
        if elapsed - self.last > self.widest[1] - self.widest[0]:
            self.widest = (self.last, elapsed)
        self.last = elapsed
        self.samples += 1

    def bounds(self, finish, minimum_samples=1):
        if not self.valid or self.samples < minimum_samples:
            return None
        if finish is not None:
            if type(finish) not in (int, float) or not self.last <= finish < math.inf:
                return None
            if finish - self.last > self.widest[1] - self.widest[0]:
                return self.last, finish
        return self.widest

    def maximum(self, finish, minimum_samples=1):
        bounds = self.bounds(finish, minimum_samples)
        return round(bounds[1] - bounds[0], 2) if bounds is not None else None


def parse_timestamp(value):
    if not isinstance(value, str):
        return None
    try:
        timestamp = datetime.fromisoformat(value)
    except ValueError:
        return None
    return timestamp if timestamp.tzinfo is not None else None


def wall_elapsed(row, started):
    timestamp = parse_timestamp(row.get("at"))
    return (timestamp - started).total_seconds() if timestamp is not None and started is not None else None


@contextmanager
def recording_output(path, started):
    with path.open("x", encoding="utf-8", buffering=1) as output:
        last_type = None

        def record(**fields):
            nonlocal last_type
            output.write(json.dumps({"at": datetime.now(timezone.utc).isoformat(), **fields}) + "\n")
            last_type = fields["type"]

        try:
            yield record
        except KeyboardInterrupt:
            if last_type not in (None, "finished", "aborted"):
                record(type="aborted", elapsed_s=round(time.monotonic() - started, 2), reason="operator_interrupt")
            raise


def elapsed_prefix(rows, seconds):
    if type(seconds) is not int or seconds < 1:
        raise ValueError("Comparison window must be a positive whole number of seconds")
    previous = 0
    for row in rows:
        elapsed = row.get("elapsed_s")
        if type(elapsed) not in (int, float) or not previous <= elapsed < math.inf:
            raise ValueError("Invalid elapsed time in comparison window")
        if row.get("type") == "start":
            raise ValueError("Unexpected start in comparison window")
        if elapsed >= seconds:
            return
        if row.get("type") in ("aborted", "finished"):
            break
        previous = elapsed
        yield row
    raise ValueError("Recording has not reached the comparison window boundary")


def summarize(path, required_sensor_sources=(), expected_identity=None, *, interim=False, window_s=None):
    with path.open(encoding="utf-8") as source:
        # An open recorder may still be writing its last line. Once it writes a
        # terminal record, even a partial append breaks the recording boundary.
        partial_tail = False

        def records():
            nonlocal partial_tail
            for number, line in enumerate(source, start=1):
                if not line.endswith("\n"):
                    partial_tail = True
                    return
                try:
                    record = json.loads(line, object_pairs_hook=unique_bench_fields)
                    if not isinstance(record, dict):
                        raise ValueError("Expected a record object")
                except (ValueError, RecursionError) as error:
                    raise ValueError(f"Recording line {number}: {error}") from error
                yield record

        rows = records()
        start = next(rows, None)
        if not start or start.get("type") != "start":
            raise ValueError("Missing start record")
        if window_s is not None:
            rows = elapsed_prefix(rows, window_s)
            interim = True
        report = summarize_rows(start, rows, required_sensor_sources, expected_identity, interim=interim, window_end_s=window_s)
        if report["terminal_record"] and partial_tail:
            raise ValueError("Unexpected partial record after terminal record")
        return report


class IdentityContinuity:
    """Bind capture and replay to the same first sample, independently of explicit pins."""

    REASONS = {
        "cube_id": "controller_state_changed",
        "equipment_revision": "equipment_revision_changed",
        "firmware_elf_sha256": "firmware_build_changed",
        "boot_session_id": "boot_session_changed",
        "running_slot": "ota_slot_changed",
    }

    def __init__(self):
        self.baseline = None
        self.changed = set()
        self.missing = set()
        self.failure_reason = None

    def observe(self, sample):
        if self.baseline is None:
            self.baseline = {field: sample.get(field) for field in self.REASONS}
        for field, initial in self.baseline.items():
            value = sample.get(field)
            if value is None:
                self.missing.add(field)
            # A legacy field absent throughout limits the evidence. Appearing
            # or disappearing mid-recording is a change, as is 0 becoming False.
            if type(value) is not type(initial) or value != initial:
                self.changed.add(field)
                if self.failure_reason is None:
                    self.failure_reason = self.REASONS[field]

    def summary(self):
        missing = self.missing if self.baseline is not None else self.REASONS
        return {"failure_reason": self.failure_reason, "changed_fields": sorted(self.changed),
                "missing_fields": sorted(missing), "limited_evidence": bool(missing)}


def replay_identity_requirements(start, expected_identity):
    requirements = dict(expected_identity or {})
    for field, header in (("cube_id", "expected_cube_id"), ("boot_session_id", "expected_boot_session_id"),
                          ("running_slot", "expected_slot"), ("equipment_revision", "expected_equipment_revision"),
                          ("firmware_elf_sha256", "expected_elf_sha256")):
        pin = start.get(header)
        if pin is None:
            continue
        if field == "equipment_revision":
            valid = type(pin) is int and 0 <= pin <= UINT32_MAX
        else:
            valid = isinstance(pin, str) and bool(pin) and pin == pin.strip()
            if valid and field in ("boot_session_id", "firmware_elf_sha256"):
                pin = pin.lower()
                pattern = BOOT_SESSION_HEX if field == "boot_session_id" else SHA256_HEX
                valid = pattern.fullmatch(pin) is not None
            if field == "running_slot":
                valid = pin in OTA_SLOTS
        if not valid:
            raise ValueError(f"Invalid recorded identity in {header}")
        if field in requirements:
            expected = requirements[field]
            if type(expected) is not type(pin) or expected != pin:
                raise ValueError(f"Recording and replay identity requirements disagree for {field}")
        requirements[field] = pin
    return requirements


def summarize_rows(start, rows, required_sensor_sources=(), expected_identity=None, *, interim=False, window_end_s=None):
    duration, interval = start.get("duration_s"), start.get("interval_s")
    if type(duration) is not int or type(interval) is not int or not 1 <= interval <= duration:
        raise ValueError("Invalid recording duration or sampling interval in start record")
    counts = Counter()
    last = start
    latest_observation_s = 0
    previous_status_slot = None
    observed_status_slots = repeated_status_attempts = 0
    first_sample = last_sample = None
    changed_fixture_fields = set()
    first_uptime = last_uptime = uptime_boot = None
    uptime_samples = 0
    same_uptime_session = True
    output_usage = {port: CountWindow(("on_ms", "starts"), saturating_fields=("starts",))
                    for port in sorted(FOUNDER_OUTPUT_IDS)}
    unhealthy_samples = 0
    paused_output_samples = 0
    zero_analog_samples = 0
    workload_errors = Counter()
    equipment_digest_reads = equipment_digest_observations = 0
    first_equipment_digest = None
    same_equipment_digest = True
    workload_routes = {"history_request": HISTORY_ROUTES, "snapshot_request": SNAPSHOT_ROUTES}
    workload_read_peaks = {kind: {} for kind in workload_routes}
    workload_size_peaks = {kind: {} for kind in workload_routes}
    client_failed_reads = Counter()
    client_503s = Counter()
    client_uncoded_failures = Counter()
    transport_failures = {}
    pending_workload_failures = Counter()
    workload_failure_windows = {}

    body_length_failures = {}
    pending_short_reads = pending_status_errors = 0
    advertised_last = received_last = None
    body_counts = {key: {"equal": 0, "different": 0} for key in ("exclusive", "shared_or_unknown")}
    write_timings = {"matched_windows": 0, "confirmed_lengths": 0, "at_least_250_ms": 0,
                     "min_last_send_us": None, "max_last_send_us": None}
    rssi_samples = 0
    weakest_rssi = strongest_rssi = None
    bracketed_rssi_windows = 0
    last_rssi_pair = None
    short_read_windows = {"equal_count_windows": 0, "different_count_windows": 0,
                          "bracketed_short_reads": 0, "send_failures_in_windows": 0,
                          "unbracketed_short_reads": 0, "last_write_reasons": {}}

    def count_client_failure(route, row, reason):
        status = row.get("status")
        transport_error = row.get("transport_error")
        if transport_error in TRANSPORT_ERRORS.values():
            transport_failures.setdefault(route, Counter())[transport_error] += 1
        if reason == "body_length":
            totals = body_length_failures.setdefault(route, {
                "count": 0, "measured": 0, "max_shortfall_bytes": None,
                "min_received_bytes": None, "max_received_bytes": None,
            })
            totals["count"] += 1
            expected, received = row.get("advertised_bytes"), row.get("received_bytes")
            if type(expected) is int and type(received) is int and 0 <= received < expected:
                if totals["measured"] == 0:
                    totals["min_received_bytes"] = totals["max_received_bytes"] = received
                else:
                    totals["min_received_bytes"] = min(totals["min_received_bytes"], received)
                    totals["max_received_bytes"] = max(totals["max_received_bytes"], received)
                totals["measured"] += 1
                totals["max_shortfall_bytes"] = max(totals["max_shortfall_bytes"] or 0, expected - received)
        client_failed_reads[route] += 1
        if type(status) is not int or not 100 <= status <= 599:
            client_uncoded_failures[route] += 1
        elif status == 503:
            client_503s[route] += 1

    client_reads = Counter()
    client_timed_reads = Counter()
    client_sized_reads = Counter()
    workload_gaps = {kind: {} for kind in workload_routes}
    status_read_peak = status_size_peak = None
    transfer_samples = Counter()
    alternating = start.get("status_encoding") == "alternating"
    paired_timing = PairedStatusTiming(interval) if alternating else None
    transport_order_ok, transport_attempts = True, 0
    transport_results = {name: {"attempts": 0, "samples": 0, "failures": 0, "short_bodies": 0,
                                "wire_bytes": 0, "decoded_bytes": 0, "read_ms_sum": 0, "read_ms_max": None}
                         for name in ("identity", "deflate")}
    block_reads = block_snapshots = 0
    storage_samples = full_storage_samples = 0
    max_storage_shortfall = None
    max_history_budget = None
    block_extrema = {}
    encoding_attempts = Counter()
    encode_us_peak = None
    wire_total = decoded_total = 0
    status_gaps = GapWindow()
    wall_gaps = GapWindow()
    started_at = parse_timestamp(start.get("at"))
    first_levels, last_levels, minima = {}, {}, {}
    window_size = 5
    memory_windows = {key: ([], deque(maxlen=window_size)) for key in MEMORY_CHANGE_FIELDS}
    observations = Counter()
    recorded_sources = start.get("required_sensor_sources", [])
    if not isinstance(recorded_sources, list) or any(
            not isinstance(source, str) or not source or source != source.strip() for source in recorded_sources):
        raise ValueError("Invalid required sensor sources in recording header")
    source_observations = dict.fromkeys([*recorded_sources, *required_sensor_sources], 0)
    zero_analog_required = start.get("require_zero_analog_setpoints", False)
    if type(zero_analog_required) is not bool:
        raise ValueError("Invalid zero analog setpoint requirement in recording header")
    for option in INVENTORY_OPTIONS:
        value = start.get(option)
        if value is not None and (type(value) is not int or value < 0):
            raise ValueError(f"Invalid recorded inventory minimum for {option}")
    first_sensor_sources = None
    source_inventory_samples = 0
    same_sensor_sources = True
    continuity = IdentityContinuity()
    identity_requirements = replay_identity_requirements(start, expected_identity)
    identity_matches = Counter()
    mqtt_connect_peak = mqtt_service_peak = cutoff_lag_peak = loop_peak = None
    mqtt_lookup_peak = None
    mqtt_tcp_peak = mqtt_connect_stack_min = None
    mqtt_tls_peak = None
    mqtt_tls_connected_samples = 0
    mqtt_connected_samples = mqtt_disconnected_samples = 0
    mqtt_lookup_pending_samples = 0
    mqtt_connect_pending_samples = Counter()
    loop_timing_samples = 0
    capture_peak_us = previous_capture = observed_capture_peak_us = None
    age_storage_reports = age_storage_allocations = 0
    capture_sequence_complete = True
    capture_counts = CountWindow(("capture_count",))
    omission_counts = {tier: CountWindow(("capture_count", field)) for tier, field in HISTORY_OMISSION_FIELDS.items()}
    stage_peaks = {}
    stage_samples = Counter()
    status_peaks = {}
    control_peaks = {}
    status_counts = CountWindow()
    status_send_failure_counts = CountWindow((STATUS_SEND_FAILURE_FIELD,))
    dashboard = HttpWindow(DASHBOARD_COUNTS, ("active", "max_elapsed_ms", "max_step_us"))
    http_input = HttpWindow(HTTP_INPUT_COUNTS, HTTP_INPUT_PEAKS)
    http_same_boot = True
    control_counts = CountWindow(CONTROL_COUNT_FIELDS)
    control_send_counts = CountWindow(("response_count", "send_failure_count"))
    mqtt_publish_peaks = {}
    mqtt_publish_counts = CountWindow(MQTT_TELEMETRY_COUNT_FIELDS)
    mqtt_virtual_peaks = {}
    mqtt_virtual_counts = CountWindow(MQTT_VIRTUAL_TELEMETRY_COUNT_FIELDS)
    compact_status_counts = CountWindow((MQTT_COMPACT_STATUS_COUNT,))
    snapshot_publish_counts = {kind: CountWindow((field,)) for kind, (field, _) in MQTT_PUBLISH_METRICS.items()}
    mqtt_lookup_counts = CountWindow(("broker_lookup_failures",))
    mqtt_tcp_counts = CountWindow(("tcp_connect_failures",))
    mqtt_service_counts = CountWindow(MQTT_SERVICE_COUNT_FIELDS)
    mqtt_receive_frame_counts = CountWindow(MQTT_RECEIVE_FRAME_COUNT_FIELDS)
    mqtt_transport_counts = CountWindow(MQTT_TRANSPORT_COUNT_FIELDS)
    mqtt_session_counts = CountWindow(("mqtt_session_count",))
    cutoff_counts = CountWindow(("deadline_count",))
    i2c_scan_counts = CountWindow(I2C_SCAN_COUNTERS)
    i2c_mux_states = set()
    route_groups = {"history": HISTORY_ROUTES, "preview": PREVIEW_ROUTES, "snapshot": SNAPSHOT_ROUTES}
    route_peaks = {group: {} for group in route_groups}
    route_counts = {group: {} for group in route_groups}
    route_send_failure_counts = {}
    for row in rows:
        kind = row["type"]
        if kind == "start" or last.get("type") in ("finished", "aborted"):
            raise ValueError("Expected one recording per log")
        last = row
        counts[kind] += 1
        elapsed = row.get("elapsed_s")
        if kind not in ("finished", "aborted") and type(elapsed) in (int, float):
            latest_observation_s = max(latest_observation_s, elapsed)
        read_ms = row.get("read_ms")
        has_read_time = type(read_ms) is int and read_ms >= 0
        if window_end_s is not None and kind in ("sample", "error"):
            # elapsed_prefix validates order and bounds before we see these rows.
            slot = int(elapsed // interval)
            if slot == previous_status_slot:
                repeated_status_attempts += 1
            else:
                observed_status_slots += 1
                previous_status_slot = slot
        if alternating and kind in ("sample", "error"):
            mode = row.get("content_encoding" if kind == "sample" else "requested_encoding")
            expected = ("identity", "deflate")[transport_attempts % 2]
            paired_timing.record(expected, row)
            transport_attempts += 1
            if mode != expected or not has_read_time:
                transport_order_ok = False
            if mode in ("identity", "deflate"):
                side = transport_results[mode]
                side["attempts"] += 1
                side["read_ms_sum"] += read_ms if has_read_time else 0
                if has_read_time:
                    side["read_ms_max"] = max(side["read_ms_max"] or 0, read_ms)
                if kind == "sample":
                    side["samples"] += 1
                    for target, field in (("wire_bytes", "bytes"), ("decoded_bytes", "decoded_bytes")):
                        value = row.get(field)
                        if type(value) is int and value > 0:
                            side[target] += value
                        else:
                            transport_order_ok = False
                else:
                    side["failures"] += 1
                    side["short_bodies"] += row.get("reason") == "body_length"
        outcome, duration = row.get("encode_outcome"), row.get("encode_us")
        if kind in ("sample", "error") and outcome in ENCODING_OUTCOMES and type(duration) is int and 0 <= duration <= UINT32_MAX:
            encoding_attempts[outcome] += 1
            encode_us_peak = max(encode_us_peak or 0, duration)
        if kind == "error":
            count_client_failure("status", row, row.get("reason"))
            pending_status_errors += 1
            if row.get("reason") == "body_length":
                pending_short_reads += 1
                advertised_last = row.get("advertised_bytes")
                received_last = row.get("received_bytes")
        if kind in workload_routes:
            route = row.get("route")
            size = row.get("bytes")
            successful = "error" not in row and row.get("status") == 200 and type(size) is int and size > 0
            if kind == "snapshot_request" and route == "memory_blocks":
                block_reads += 1
            if kind == "snapshot_request" and route == "memory_blocks" and successful:
                try:
                    regions = memory_regions({"version": 1, **(row.get("memory_regions") or {})})
                except (TypeError, ValueError):
                    regions = {}
                if regions:
                    block_snapshots += 1
                if regions and "history_storage" in row:
                    sizes = history_storage(row["history_storage"])
                    missing = sizes["psram_budget_bytes"] - sum(sizes[key] for key in HISTORY_ALLOCATIONS)
                    storage_samples += 1
                    full_storage_samples += int(missing == 0 and all(sizes[key] for key in HISTORY_ALLOCATIONS))
                    max_storage_shortfall = max(max_storage_shortfall or 0, missing)
                    max_history_budget = max(max_history_budget or 0, sizes["psram_budget_bytes"])
                for name, region in regions.items():
                    current = block_extrema.setdefault(name, {})
                    free, largest = region["free_bytes"], region["largest_block_bytes"]
                    for field, value, select in (("min_free_bytes", free, min), ("min_largest_block_bytes", largest, min),
                                                 ("max_free_blocks", region["free_blocks"], max),
                                                 ("max_bytes_outside_largest_block", free - largest, max)):
                        current[field] = select(current.get(field, value), value)
            if kind == "snapshot_request" and route == "equipment_configuration":
                equipment_digest_reads += 1
                digest = row.get("equipment_sha256")
                if successful and isinstance(digest, str) and SHA256_HEX.fullmatch(digest):
                    equipment_digest_observations += 1
                    digest = digest.lower()
                    if first_equipment_digest is None:
                        first_equipment_digest = digest
                    same_equipment_digest &= first_equipment_digest == digest
            workload_errors[kind] += not successful
            if route in workload_routes[kind]:
                key = f"{kind.removesuffix('_request')}/{route}"
                client_reads[key] += 1
                if not successful:
                    count_client_failure(key, row, row.get("error"))
                    pending_workload_failures[key] += 1
                    totals = workload_failure_windows.setdefault(key, {
                        "unbracketed_reads": 0, "bracketed_reads": 0, "windows": 0,
                        "unchanged_windows": 0, "responses_in_windows": 0, "send_failures_in_windows": 0,
                    })
                    totals["unbracketed_reads"] += 1
                client_timed_reads[key] += has_read_time
                if has_read_time:
                    peaks = workload_read_peaks[kind]
                    peaks[route] = max(peaks.get(route, 0), read_ms)
                if successful:
                    client_sized_reads[key] += 1
                    peaks = workload_size_peaks[kind]
                    peaks[route] = max(peaks.get(route, 0), size)
                    gaps = workload_gaps[kind]
                    if route not in gaps:
                        gaps[route] = GapWindow()
                    gaps[route].record(row.get("elapsed_s"))
        if kind != "sample":
            continue
        client_timed_reads["status"] += has_read_time
        if has_read_time:
            status_read_peak = read_ms if status_read_peak is None else max(status_read_peak, read_ms)
        size = row.get("bytes")
        if type(size) is int and size > 0:
            client_sized_reads["status"] += 1
            status_size_peak = max(status_size_peak or 0, size)
            encoding, decoded = row.get("content_encoding"), row.get("decoded_bytes")
            if encoding in ("identity", "deflate") and type(decoded) is int and decoded > 0:
                transfer_samples[encoding] += 1
                wire_total += size
                decoded_total += decoded

        continuity.observe(row)
        if first_sample is None:
            first_sample = row
        else:
            for field in INVENTORY_MINIMUMS:
                initial, current = first_sample.get(field), row.get(field)
                if type(current) is not type(initial) or current != initial:
                    changed_fixture_fields.add(field)
        rssi = wifi_rssi(row.get("wifi_rssi_dbm"))
        if rssi is not None:
            rssi_samples += 1
            weakest_rssi = rssi if weakest_rssi is None else min(weakest_rssi, rssi)
            strongest_rssi = rssi if strongest_rssi is None else max(strongest_rssi, rssi)
        if pending_short_reads:
            delta = status_failure_delta(last_sample, row)
            if delta is None:
                short_read_windows["unbracketed_short_reads"] += pending_short_reads
            else:
                if pending_status_errors == pending_short_reads == delta:
                    compare_last_write(write_timings, last_sample, row, delta, advertised_last)
                    if delta == 1:
                        compare_short_body(body_counts, last_sample, row, advertised_last, received_last)
                before_rssi = wifi_rssi(last_sample.get("wifi_rssi_dbm"))
                if before_rssi is not None and rssi is not None:
                    bracketed_rssi_windows += 1
                    last_rssi_pair = {"before_dbm": before_rssi, "after_dbm": rssi,
                                      "short_reads": pending_short_reads, "send_failure_delta": delta}
                key = "equal_count_windows" if delta == pending_short_reads else "different_count_windows"
                short_read_windows[key] += 1
                short_read_windows["bracketed_short_reads"] += pending_short_reads
                short_read_windows["send_failures_in_windows"] += delta
                detail = status_write_failure(row.get("last_status_write_failure"))
                if delta and detail:
                    reasons = short_read_windows["last_write_reasons"]
                    reasons[detail["reason"]] = reasons.get(detail["reason"], 0) + 1
        pending_short_reads = pending_status_errors = 0
        advertised_last = received_last = None
        if pending_workload_failures and same_controller_boot(last_sample, row):
            for key, reads in pending_workload_failures.items():
                group, route = key.split("/", 1)
                before = workload_send_counts(last_sample, group, route)
                after = workload_send_counts(row, group, route)
                if before is None or after is None or any(not a <= b < UINT32_MAX for a, b in zip(before, after)):
                    continue
                totals = workload_failure_windows[key]
                totals["unbracketed_reads"] -= reads
                totals["bracketed_reads"] += reads
                totals["windows"] += 1
                totals["unchanged_windows"] += before == after
                totals["responses_in_windows"] += after[0] - before[0]
                totals["send_failures_in_windows"] += after[1] - before[1]
        pending_workload_failures.clear()
        last_sample = row
        usage = row.get("output_command_usage")
        if isinstance(usage, dict):
            for port, window in output_usage.items():
                window.record(command_usage(usage.get(port)))
        uptime, boot = row.get("uptime_s"), row.get("boot_session_id")
        if type(uptime) is int and uptime >= 0 and isinstance(boot, str) and BOOT_SESSION_HEX.fullmatch(boot):
            if first_uptime is None:
                first_uptime, uptime_boot = uptime, boot
            elif boot != uptime_boot or uptime < last_uptime:
                same_uptime_session = False
            last_uptime = uptime
            uptime_samples += 1
        sources = row.get("valid_sensor_sources")
        if isinstance(sources, list):
            observed_sources = {source for source in sources if isinstance(source, str) and source}
            for source in source_observations.keys() & observed_sources:
                source_observations[source] += 1
            if (type(row.get("valid_sensor_count")) is int and
                    len(observed_sources) == len(sources) == row["valid_sensor_count"]):
                source_inventory_samples += 1
                if first_sensor_sources is None:
                    first_sensor_sources = observed_sources
                elif observed_sources != first_sensor_sources:
                    same_sensor_sources = False
        for field, expected in identity_requirements.items():
            observed = row.get(field)
            if type(observed) is type(expected) and observed == expected:
                identity_matches[field] += 1
        unhealthy_samples += row["healthy"] is not True
        if row.get("paused") is True and all_output_duties_zero(row.get("output_duties")):
            paused_output_samples += 1
        if exact_zero_readings(row.get("analog_setpoints_v"), FOUNDER_ANALOG_OUTPUT_IDS):
            zero_analog_samples += 1
        status_gaps.record(row["elapsed_s"])
        wall_gaps.record(wall_elapsed(row, started_at))

        for key in SAMPLE_MINIMUMS:
            value = row.get(key)
            if type(value) is int and value >= 0:
                minima[key] = min(minima.get(key, value), value)
                observations[SAMPLE_MINIMUMS[key]] += 1
                if key in memory_windows:
                    early, late = memory_windows[key]
                    if len(early) < window_size:
                        early.append(value)
                    late.append(value)
                if key in ("free_heap", "free_psram"):
                    first_levels.setdefault(key, value)
                    last_levels[key] = value
        mqtt_connected_samples += row.get("mqtt_connected") is True
        mqtt_disconnected_samples += row.get("mqtt_connected") is False
        tls = row.get("mqtt_tls")
        if isinstance(tls, dict) and tls.get("enabled") is True:
            mqtt_tls_connected_samples += row.get("mqtt_connected") is True
            tls_max = uint32_fields(tls, MQTT_TLS_FIELDS).get("max_tls_handshake_ms")
            if tls_max is not None:
                mqtt_tls_peak = tls_max if mqtt_tls_peak is None else max(mqtt_tls_peak, tls_max)
        mqtt_connect = uint32_fields(row, ("mqtt_max_connect_ms",)).get("mqtt_max_connect_ms")
        if mqtt_connect is not None:
            mqtt_connect_peak = mqtt_connect if mqtt_connect_peak is None else max(mqtt_connect_peak, mqtt_connect)
        mqtt_lookup = row.get("mqtt_broker_lookup")
        lookup_values = uint32_fields(mqtt_lookup, MQTT_LOOKUP_FIELDS)
        lookup_max = lookup_values.get("max_broker_lookup_ms")
        if lookup_max is not None:
            mqtt_lookup_peak = lookup_max if mqtt_lookup_peak is None else max(mqtt_lookup_peak, lookup_max)
        mqtt_lookup_counts.record(lookup_values)
        if isinstance(mqtt_lookup, dict) and mqtt_lookup.get("broker_lookup_pending") is True:
            mqtt_lookup_pending_samples += 1
        mqtt_tcp = row.get("mqtt_tcp_connect")
        tcp_values = uint32_fields(mqtt_tcp, MQTT_TCP_FIELDS)
        tcp_max = tcp_values.get("max_tcp_connect_ms")
        if tcp_max is not None:
            mqtt_tcp_peak = tcp_max if mqtt_tcp_peak is None else max(mqtt_tcp_peak, tcp_max)
        connect_stack = tcp_values.get("minimum_free_mqtt_connect_stack")
        if connect_stack is not None:
            mqtt_connect_stack_min = connect_stack if mqtt_connect_stack_min is None else min(
                mqtt_connect_stack_min, connect_stack)
        mqtt_tcp_counts.record(tcp_values)
        if isinstance(mqtt_tcp, dict):
            for flag in MQTT_TCP_FLAGS:
                mqtt_connect_pending_samples[flag] += mqtt_tcp.get(flag) is True
        mqtt_service = row.get("mqtt_max_service_us")
        if type(mqtt_service) is int and mqtt_service >= 0:
            mqtt_service_peak = mqtt_service if mqtt_service_peak is None else max(mqtt_service_peak, mqtt_service)
        mqtt_service_counts.record(uint32_fields(row.get("mqtt_service_counts"), MQTT_SERVICE_COUNT_FIELDS))
        mqtt_receive_frame_counts.record(uint32_fields(
            row.get("mqtt_receive_frame_counts"), MQTT_RECEIVE_FRAME_COUNT_FIELDS))
        mqtt_transport_counts.record(uint32_fields(row.get("mqtt_transport_counts"), MQTT_TRANSPORT_COUNT_FIELDS))
        mqtt_session_counts.record(uint32_fields(row, ("mqtt_session_count",)))
        mqtt_publish_timing = mqtt_telemetry_timing(row.get("mqtt_telemetry_timing"))
        if mqtt_publish_timing is not None:
            update_timing_peaks(mqtt_publish_peaks, mqtt_publish_timing)
        mqtt_publish_counts.record(mqtt_telemetry_counts(row.get("mqtt_telemetry_counts")))
        virtual_publish = row.get("mqtt_virtual_telemetry")
        virtual_timing = mqtt_telemetry_timing(virtual_publish)
        if virtual_timing is not None:
            update_timing_peaks(mqtt_virtual_peaks, virtual_timing)
        mqtt_virtual_counts.record(uint32_fields(virtual_publish, MQTT_VIRTUAL_TELEMETRY_COUNT_FIELDS))
        publish_counts = row.get("mqtt_snapshot_publish_counts")
        status_field = MQTT_PUBLISH_METRICS["status"][0]
        status_counts_sample = uint32_fields(publish_counts, (status_field, MQTT_COMPACT_STATUS_COUNT))
        if (len(status_counts_sample) == 2 and
                status_counts_sample[MQTT_COMPACT_STATUS_COUNT] <= status_counts_sample[status_field]):
            compact_status_counts.record(status_counts_sample)
        for kind, timing in (("status", mqtt_publish_timing), ("virtual", virtual_timing)):
            field, _ = MQTT_PUBLISH_METRICS[kind]
            count = uint32_fields(publish_counts, (field,))
            # Once a publish succeeds, the since-boot send peak must be present on each sample.
            if count.get(field) == 0 or (timing is not None and "max_send_us" in timing):
                snapshot_publish_counts[kind].record(count)
        cutoff = cutoff_timing(row.get("timed_digital_cutoff"))
        if cutoff is not None:
            if cutoff["deadline_count"]:
                lag = cutoff["max_lag_us"]
                cutoff_lag_peak = lag if cutoff_lag_peak is None else max(cutoff_lag_peak, lag)
            cutoff_counts.record(cutoff)
        scan = i2c_root_scan(row.get("i2c_root_scan"))
        if scan is not None:
            i2c_scan_counts.record(scan)
            i2c_mux_states.add(scan["mux_state"])

        loop = row.get("loop_timing")
        max_loop = uint32_fields(loop, ("max_us",)).get("max_us")
        if max_loop is not None:
            loop_timing_samples += 1
            if loop_peak is None or max_loop > loop_peak["max_us"]:
                loop_peak = loop
        stages = loop.get("max_stage_us") if isinstance(loop, dict) else None
        if isinstance(stages, dict):
            for stage, duration in uint32_fields(stages, stages).items():
                stage_peaks[stage] = max(stage_peaks.get(stage, 0), duration)
                if stage in LOOP_STAGES:
                    stage_samples[stage] += 1
        capture = history_capture_timing(row.get("history_capture_timing"))
        if capture is not None:
            if "sample_ages_retained" in capture:
                age_storage_reports += 1
                age_storage_allocations += int(capture["sample_ages_retained"])
            for window in omission_counts.values():
                window.record(capture)
            capture_peak_us = max(capture_peak_us or 0, capture["max_capture_us"])
            if previous_capture is not None:
                advance = capture["capture_count"] - previous_capture["capture_count"]
                if advance == 1:
                    duration_us = capture["last_capture_us"]
                    observed_capture_peak_us = max(observed_capture_peak_us or 0, duration_us)
                    if capture["max_capture_us"] != max(previous_capture["max_capture_us"], duration_us):
                        capture_sequence_complete = False
                elif advance != 0 or any(capture[field] != previous_capture[field]
                                         for field in ("last_capture_us", "max_capture_us")):
                    capture_sequence_complete = False
            previous_capture = capture
            capture_counts.record(capture)
        untouched = row.get("untouched_http_routes")
        http_same_boot &= same_controller_boot(first_sample, row)
        dashboard.record(dashboard_timing(row.get("dashboard_http_timing")))
        http_input.record(http_input_timing(row.get("http_input")))
        status_timing = http_timing(row.get("status_http_timing"))
        if status_timing is not None:
            update_timing_peaks(status_peaks, status_timing)
            status_counts.record(status_timing)
        elif isinstance(untouched, dict) and untouched.get("status") is True:
            status_counts.record(dict.fromkeys(HTTP_COUNT_FIELDS, 0))
        status_send_failure_counts.record(uint32_fields(row, (STATUS_SEND_FAILURE_FIELD,)))
        control_timing = control_http_timing(row.get("control_http_timing"))
        if control_timing is not None:
            update_timing_peaks(control_peaks, control_timing)
            control_counts.record(control_timing)
            control_send_counts.record(control_timing)
        for group, routes in route_groups.items():
            raw_timings = row.get(f"{group}_http_timing", {})
            timings = route_timings(raw_timings, routes)
            windows = route_counts[group]
            zero_routes = untouched.get(group) if isinstance(untouched, dict) else None
            if isinstance(zero_routes, list) and isinstance(raw_timings, dict):
                for route in routes:
                    if route in zero_routes and route not in raw_timings:
                        if route not in windows:
                            windows[route] = CountWindow()
                        windows[route].record(dict.fromkeys(HTTP_COUNT_FIELDS, 0))
                        key = f"{group}/{route}"
                        if key not in route_send_failure_counts:
                            route_send_failure_counts[key] = CountWindow(ROUTE_SEND_FIELDS)
                        route_send_failure_counts[key].record(dict.fromkeys(ROUTE_SEND_FIELDS, 0))
            for route, timing in timings.items():
                update_timing_peaks(route_peaks[group].setdefault(route, {}), timing)
                if "send_failure_count" in timing:
                    key = f"{group}/{route}"
                    if key not in route_send_failure_counts:
                        route_send_failure_counts[key] = CountWindow(ROUTE_SEND_FIELDS)
                    route_send_failure_counts[key].record(timing)
                if "response_count" in timing:
                    if route not in windows:
                        windows[route] = CountWindow()
                    windows[route].record(timing)
    first_sample = first_sample or {}
    changed_fixture_fields.update(continuity.changed)
    terminal_record = last["type"] if last["type"] in ("finished", "aborted") else None
    errors = counts["error"]
    discontinuities = counts["uptime_discontinuity"]
    completion_failure = None
    if terminal_record == "aborted":
        elapsed = last.get("elapsed_s")
        if type(elapsed) not in (int, float) or not 0 <= elapsed < math.inf:
            completion_failure = "invalid_terminal_duration"
        elif elapsed < latest_observation_s:
            completion_failure = "terminal_before_observation"
        else:
            completion_failure = "recording_aborted"
    elif terminal_record is None and not interim:
        completion_failure = "missing_terminal_record"
    elif terminal_record == "finished":
        elapsed = last.get("elapsed_s")
        if type(elapsed) not in (int, float) or not 0 <= elapsed < math.inf:
            completion_failure = "invalid_terminal_duration"
        elif elapsed < start["duration_s"]:
            completion_failure = "short_recording"
        elif elapsed < latest_observation_s:
            completion_failure = "terminal_before_observation"
        else:
            expected_totals = {
                "samples": counts["sample"],
                "failures": errors + unhealthy_samples + sum(workload_errors.values()),
                "uptime_discontinuities": discontinuities,
            }
            if any(field in last and (type(last[field]) is not int or last[field] != total)
                   for field, total in expected_totals.items()):
                completion_failure = "terminal_counter_mismatch"
    complete = terminal_record == "finished" and completion_failure is None
    interim = interim and terminal_record is None
    has_coverage_end = terminal_record == "finished" or interim
    coverage_end = last.get("elapsed_s", 0) if has_coverage_end else None
    if window_end_s is not None:
        coverage_end = window_end_s
    coverage_wall_end = wall_elapsed(last, started_at) if has_coverage_end else None
    widest_wall_window = None
    if not has_coverage_end or coverage_wall_end is not None:
        widest_wall_window = wall_gaps.bounds(coverage_wall_end, minimum_samples=2)
    healthy_samples = counts["sample"] > 0 and not (errors or unhealthy_samples or discontinuities or continuity.changed)
    history_routes = start.get("history_routes", [])
    snapshot_routes = start.get("snapshot_routes", [])
    status_poll_slots = None
    if window_end_s is not None:
        scheduled_slots = (window_end_s + interval - 1) // interval
        status_poll_slots = {"scheduled": scheduled_slots, "observed": observed_status_slots,
                             "missing": scheduled_slots - observed_status_slots,
                             "repeated_attempts": repeated_status_attempts}
    planned_gap = start.get("planned_route_gap_s")
    if planned_gap is not None and (type(planned_gap) not in (int, float) or not 0 < planned_gap < math.inf or
                                    not (history_routes or snapshot_routes)):
        raise ValueError("Invalid planned workload gap in recording header")
    missing_history = [route for route in history_routes if route not in workload_size_peaks["history_request"]]
    missing_snapshots = [route for route in snapshot_routes if route not in workload_size_peaks["snapshot_request"]]
    return {
        "firmware": start["firmware"],
        "planned_route_gap_s": planned_gap,
        **({"status_poll_slots": status_poll_slots} if status_poll_slots is not None else {}),
        "requested_status_encoding": start.get("status_encoding"),
        "alternating_status": {"order_and_measurements_complete": transport_order_ok, "modes": transport_results,
                               "paired_read_timing": paired_timing.result(transport_attempts)}
                              if alternating else None,
        "expected_equipment_sha256": start.get("expected_equipment_sha256"),
        "equipment_digest_evidence": {"reads": equipment_digest_reads, "observed": equipment_digest_observations,
                                      "first": first_equipment_digest, "stable": same_equipment_digest and
                                      equipment_digest_observations > 0 and equipment_digest_reads == equipment_digest_observations},
        "cube_id": first_sample.get("cube_id"),
        "firmware_elf_sha256": first_sample.get("firmware_elf_sha256"),
        "running_slot": first_sample.get("running_slot"),
        "boot_session_id": first_sample.get("boot_session_id"),
        "equipment_revision": first_sample.get("equipment_revision"),
        "expected_cube_id": start.get("expected_cube_id"),
        "expected_elf_sha256": start.get("expected_elf_sha256"),
        "expected_boot_session_id": start.get("expected_boot_session_id"),
        "expected_slot": start.get("expected_slot"),
        "expected_equipment_revision": start.get("expected_equipment_revision"),
        "min_configured_equipment": start.get("min_configured_equipment"),
        "min_automatic_rules": start.get("min_automatic_rules"),
        "min_valid_sensors": start.get("min_valid_sensors"),
        "expected_valid_sensor_sources": start.get("required_sensor_sources", []),
        "valid_sensor_inventory": {
            "first_sources": sorted(first_sensor_sources) if first_sensor_sources is not None else None,
            "samples_with_evidence": source_inventory_samples,
            "stable": source_inventory_samples == counts["sample"] and source_inventory_samples > 0 and same_sensor_sources,
        },
        "required_sensor_source_checks": {
            source: {"samples_with_valid_signal": observed, "passed": observed == counts["sample"] and observed > 0}
            for source, observed in source_observations.items()
        },
        "identity_continuity": continuity.summary(),
        "controller_identity_checks": {
            field: {
                "expected": expected,
                "matching_samples": identity_matches[field],
                "passed": identity_matches[field] == counts["sample"] and counts["sample"] > 0,
            }
            for field, expected in identity_requirements.items()
        },
        "requested_duration_s": start["duration_s"],
        "interval_s": start["interval_s"],
        "recorded_duration_s": None if completion_failure == "invalid_terminal_duration" else last.get("elapsed_s", 0),
        "started_at_utc": start.get("at"),
        "last_record_at_utc": last.get("at"),
        "finished_at_utc": last.get("at") if last["type"] == "finished" else None,
        "complete": complete,
        "completion_failure": completion_failure,
        "status_checks_passed": complete and healthy_samples,
        "terminal_record": terminal_record,
        **({"interim_status_checks_passed": healthy_samples} if interim else {}),
        "abort_reason": last.get("reason") if last["type"] == "aborted" else None,
        **(sensor_abort_report(last, recorded_sources) if terminal_record == "aborted" else {}),
        "samples": counts["sample"],
        "changed_fixture_fields": sorted(changed_fixture_fields),
        "errors": errors,
        "unhealthy_samples": unhealthy_samples,
        "paused_output_samples": paused_output_samples,
        "output_command_usage": {port: window.summarize() for port, window in output_usage.items()},
        "zero_analog_setpoint_samples": zero_analog_samples,
        "require_zero_analog_setpoints": zero_analog_required,
        "uptime_discontinuities": discontinuities,
        "controller_uptime": {
            "first_s": first_uptime, "last_s": last_uptime, "samples_with_evidence": uptime_samples,
            "advance_s": last_uptime - first_uptime if same_uptime_session and uptime_samples > 1 else None,
        },
        "max_sample_gap_s": status_gaps.maximum(coverage_end, minimum_samples=2),
        "sample_gap_window_s": status_gaps.bounds(coverage_end, minimum_samples=2),
        "wall_clock_gap_window_s": widest_wall_window,
        "max_wall_clock_gap_s": (round(widest_wall_window[1] - widest_wall_window[0], 2)
                                 if widest_wall_window is not None else None),
        "status_read_peak_ms": status_read_peak,
        "fixed_history_storage": {"samples": storage_samples, "fully_allocated_samples": full_storage_samples,
                                  "max_psram_shortfall_bytes": max_storage_shortfall,
                                  "max_psram_budget_bytes": max_history_budget},
        "byte_addressable_memory": {"reads": block_reads, "snapshots": block_snapshots, "regions": block_extrema},
        "status_encoder": {"attempts_by_outcome": dict(encoding_attempts), "peak_us": encode_us_peak},
        "status_transfer": {"samples_by_encoding": dict(transfer_samples), "wire_bytes": wire_total,
                            "decoded_bytes": decoded_total},
        "route_http_send_failure_counts": {key: window.summarize()
                                           for key, window in route_send_failure_counts.items()},
        "wifi_signal": {"samples_with_rssi": rssi_samples, "weakest_dbm": weakest_rssi,
                        "strongest_dbm": strongest_rssi, "short_read_windows_with_rssi": bracketed_rssi_windows,
                        "latest_short_read_window_with_rssi": last_rssi_pair},
        "http_body_length_failures": body_length_failures,
        "status_short_read_timing": write_timings,
        "status_short_body_byte_comparison": body_counts,
        "status_short_read_windows": {
            **short_read_windows, "unbracketed_short_reads": short_read_windows["unbracketed_short_reads"] + pending_short_reads
        },
        "http_transport_failures_by_route": transport_failures,
        "workload_failure_windows": workload_failure_windows,
        "http_client_failures": {
            route: {"failed_reads": client_failed_reads[route], "http_503": client_503s[route],
                    "failures_without_status": client_uncoded_failures[route]}
            for route in ("status", *client_reads)
        },
        "http_client_read_coverage": {
            key: {"reads": count, "timed_reads": client_timed_reads[key], "sized_reads": client_sized_reads[key]}
            for key, count in {"status": counts["sample"], **client_reads}.items()
        },
        "status_response_peak_bytes": status_size_peak,
        "memory_window_samples": window_size,
        "memory_change_bytes": {
            key: {"first_median": median(early), "last_median": median(late),
                  "change": median(late) - median(early)}
            for key, (early, late) in memory_windows.items()
            if counts["sample"] >= 2 * window_size and same_uptime_session and uptime_samples == counts["sample"]
            and observations[MEMORY_SAMPLE_MINIMUMS[key]] == counts["sample"]
        },
        "free_heap_first_bytes": first_levels.get("free_heap"),
        "free_heap_last_bytes": last_levels.get("free_heap"),
        "free_psram_first_bytes": first_levels.get("free_psram"),
        "free_psram_last_bytes": last_levels.get("free_psram"),
        "first_sample_memory_bytes": uint32_fields(first_sample, MEMORY_SAMPLE_MINIMUMS),
        "last_sample_memory_bytes": uint32_fields(last_sample, MEMORY_SAMPLE_MINIMUMS),
        **{summary_key: minima.get(key) for key, summary_key in SAMPLE_MINIMUMS.items()},
        "memory_metric_sample_counts": {metric: observations[metric] for metric in MEMORY_SAMPLE_MINIMUMS.values()},
        "memory_floor_sample_counts": {name: observations[key] for name, key in MEMORY_FLOORS.items()},
        "inventory_sample_counts": {key: observations[summary] for key, summary in INVENTORY_MINIMUMS.items()},
        "loop_peak": loop_peak,
        "loop_timing_samples": loop_timing_samples,
        "history_capture_peak_us": capture_peak_us,
        "history_capture_window_peak_us": (
            observed_capture_peak_us if capture_sequence_complete and capture_counts.samples == counts["sample"]
            and same_uptime_session and uptime_samples == counts["sample"]
            and previous_capture and previous_capture["capture_count"] < UINT32_MAX else None
        ),
        "history_capture_counts": capture_counts.summarize(),
        "history_sample_age_storage": {"reported_samples": age_storage_reports, "allocated_samples": age_storage_allocations},
        "history_omission_counts": {tier: window.summarize() for tier, window in omission_counts.items()},
        "max_stage_us": stage_peaks,
        "loop_stage_samples": dict(stage_samples),
        "mqtt_connect_peak_since_boot_ms": mqtt_connect_peak,
        "mqtt_connected_samples": mqtt_connected_samples,
        "mqtt_disconnected_samples": mqtt_disconnected_samples,
        "mqtt_broker_lookup_peak_since_boot_ms": mqtt_lookup_peak,
        "mqtt_broker_lookup_pending_samples": mqtt_lookup_pending_samples,
        "mqtt_broker_lookup_counts": mqtt_lookup_counts.summarize(),
        "mqtt_tcp_connect_peak_since_boot_ms": mqtt_tcp_peak,
        "mqtt_tls_handshake_peak_since_boot_ms": mqtt_tls_peak,
        "mqtt_tls_connected_samples": mqtt_tls_connected_samples,
        "minimum_free_mqtt_connect_stack_bytes": mqtt_connect_stack_min,
        "mqtt_tcp_pending_samples": mqtt_connect_pending_samples["tcp_connect_pending"],
        "mqtt_handshake_pending_samples": mqtt_connect_pending_samples["broker_handshake_pending"],
        "mqtt_tcp_connect_counts": mqtt_tcp_counts.summarize(),
        "mqtt_service_peak_since_boot_us": mqtt_service_peak,
        "mqtt_service_counts": mqtt_service_counts.summarize(),
        "mqtt_receive_frame_counts": mqtt_receive_frame_counts.summarize(),
        "mqtt_transport_counts": mqtt_transport_counts.summarize(),
        "mqtt_session_counts": mqtt_session_counts.summarize(),
        "mqtt_telemetry_peaks_since_boot": mqtt_publish_peaks,
        "mqtt_telemetry_counts": mqtt_publish_counts.summarize(),
        "mqtt_virtual_telemetry_peaks_since_boot": mqtt_virtual_peaks,
        "mqtt_virtual_telemetry_counts": mqtt_virtual_counts.summarize(),
        "mqtt_compact_status_counts": compact_status_counts.summarize(),
        "mqtt_snapshot_publish_counts": {kind: window.summarize()
                                         for kind, window in snapshot_publish_counts.items()},
        "timed_digital_cutoff_peak_since_boot_us": cutoff_lag_peak,
        "timed_digital_cutoff_counts": cutoff_counts.summarize(),
        "i2c_root_scan_counts": i2c_scan_counts.summarize(),
        "i2c_mux_states": sorted(i2c_mux_states),
        "status_http_peaks_since_boot": status_peaks,
        "control_http_peaks_since_boot": control_peaks,
        "history_http_peaks_since_boot": route_peaks["history"],
        "preview_http_peaks_since_boot": route_peaks["preview"],
        "snapshot_http_peaks_since_boot": route_peaks["snapshot"],
        "status_http_counts": status_counts.summarize(),
        "status_http_send_failure_counts": status_send_failure_counts.summarize(),
        "dashboard_http_window": dashboard.summarize(http_same_boot),
        "http_input_window": http_input.summarize(http_same_boot),
        "control_http_counts": control_counts.summarize(),
        "control_http_send_counts": control_send_counts.summarize(),
        "history_http_counts": {route: window.summarize() for route, window in route_counts["history"].items()},
        "preview_http_counts": {route: window.summarize() for route, window in route_counts["preview"].items()},
        "snapshot_http_counts": {route: window.summarize() for route, window in route_counts["snapshot"].items()},
        "workload_checks_passed": not (missing_history or missing_snapshots or any(workload_errors.values())),
        "workload_route_gap_windows_s": {
            f"{kind.removesuffix('_request')}/{route}": window.bounds(coverage_end)
            for kind, routes in workload_gaps.items() for route, window in routes.items()
        },
        "max_workload_route_gaps_s": {
            f"{kind.removesuffix('_request')}/{route}": window.maximum(coverage_end)
            for kind, routes in workload_gaps.items() for route, window in routes.items()
        },
        "history_workload": {
            "routes": history_routes,
            "series": start.get("history_series"),
            "requests": counts["history_request"],
            "errors": workload_errors["history_request"],
            "read_peaks_ms": workload_read_peaks["history_request"],
            "response_peaks_bytes": workload_size_peaks["history_request"],
            "routes_without_success": missing_history,
        },
        "snapshot_workload": {
            "routes": snapshot_routes,
            "requests": counts["snapshot_request"],
            "errors": workload_errors["snapshot_request"],
            "read_peaks_ms": workload_read_peaks["snapshot_request"],
            "response_peaks_bytes": workload_size_peaks["snapshot_request"],
            "routes_without_success": missing_snapshots,
        },
    }


def output_ports(status):
    try:
        auxiliary = status["outputs"]
        if (not isinstance(auxiliary, list) or len(auxiliary) != len(FOUNDER_AUX_OUTPUT_IDS) or
                {output["id"] for output in auxiliary} != FOUNDER_AUX_OUTPUT_IDS):
            return None
        ports = {output["id"]: output for output in auxiliary}
        ports.update(FAN1=status["fan1"], FAN2=status["fan2"])
        return ports
    except (KeyError, TypeError):
        return None


def reported_output_duties(status):
    ports = output_ports(status)
    if ports is None:
        return None
    try:
        return {port: row["percent" if port in FOUNDER_AUX_OUTPUT_IDS else "current_pct"]
                for port, row in ports.items()}
    except (KeyError, TypeError):
        return None


def command_usage(row):
    if not isinstance(row, dict):
        return None
    on_ms, starts = row.get("on_ms"), row.get("starts")
    if type(on_ms) is not int or not 0 <= on_ms < 2**64 or type(starts) is not int or not 0 <= starts <= UINT32_MAX:
        return None
    return {"on_ms": on_ms, "starts": starts}


def reported_output_usage(status):
    ports = output_ports(status) or {}
    return {port: usage for port, row in ports.items()
            if isinstance(row, dict) and (usage := command_usage(row.get("commanded_usage_since_boot"))) is not None}


def reported_analog_setpoints(status):
    outputs = status.get("outputs")
    if not isinstance(outputs, list):
        return None
    setpoints = {}
    for output in outputs:
        if not isinstance(output, dict) or not isinstance(output.get("id"), str):
            return None
        port = output["id"]
        if port in FOUNDER_ANALOG_OUTPUT_IDS:
            value = output.get("voltage_setpoint")
            if port in setpoints or type(value) not in (int, float) or not 0 <= value <= 10:
                return None
            setpoints[port] = value
    return setpoints if setpoints.keys() == FOUNDER_ANALOG_OUTPUT_IDS else None


def exact_zero_readings(readings, ids):
    return (isinstance(readings, dict) and readings.keys() == ids and
            all(type(value) in (int, float) and value == 0 for value in readings.values()))


def all_output_duties_zero(duties):
    return exact_zero_readings(duties, FOUNDER_OUTPUT_IDS)


def reports_all_outputs_off(status):
    return all_output_duties_zero(reported_output_duties(status))


def equipment_inventory(status):
    rows = status.get("equipment")
    fans = status.get("fan_ports")
    if (status.get("equipment_settings_ok") is not True or not isinstance(rows, list) or
            not isinstance(fans, list) or len(fans) != FOUNDER_PWM_PORTS or
            any(not isinstance(fan, dict) or type(fan.get("enabled")) is not bool for fan in fans)):
        return None, None
    ids = set()
    for row in rows:
        slot = row.get("id") if isinstance(row, dict) else None
        if not isinstance(slot, str) or slot not in FOUNDER_EQUIPMENT_IDS or slot in ids:
            return None, None
        ids.add(slot)
    configured = rows + [fan for fan in fans if fan["enabled"]]
    rule_count = 0
    for row in configured:
        mode = row.get("mode")
        if mode not in ("automatic", "manual", "scheduled"):
            return len(configured), None
        if mode == "automatic":
            automation = row.get("automation")
            rules = automation.get("rules") if isinstance(automation, dict) else None
            if (not isinstance(rules, list) or len(rules) > FOUNDER_RULES_PER_SLOT or
                    any(not isinstance(rule, dict) for rule in rules)):
                return len(configured), None
            rule_count += len(rules)
    return len(configured), rule_count


def check_memory_floors(report, floors):
    checks = {}
    for name, required in floors.items():
        measured = report[MEMORY_FLOORS[name]]
        observed = report["memory_floor_sample_counts"][name]
        checks[name] = {
            "measured_bytes": measured,
            "required_min_bytes": required,
            "samples_with_value": observed,
            "passed": observed == report["samples"] and measured is not None and measured >= required,
        }
    return checks


def check_inventory_floors(report, floors):
    checks = {}
    for option, required in floors.items():
        field = INVENTORY_OPTIONS[option]
        measured = report[INVENTORY_MINIMUMS[field]]
        observed = report["inventory_sample_counts"][field]
        checks[field] = {
            "measured_minimum": measured,
            "required_minimum": required,
            "samples_with_value": observed,
            "passed": observed == report["samples"] and measured is not None and measured >= required,
        }
    return checks


def bench_fixture_checks(report, additional_floors=None, require_zero_analog=False):
    result = {}
    floors = {option: report[option] for option in INVENTORY_OPTIONS if report[option] is not None}
    for option, value in (additional_floors or {}).items():
        floors[option] = max(value, floors.get(option, 0))
    if floors:
        checks = check_inventory_floors(report, floors)
        result["inventory_floor_checks"] = checks
        result["inventory_floors_passed"] = all(check["passed"] for check in checks.values())
    if require_zero_analog or report["require_zero_analog_setpoints"]:
        observed = report["zero_analog_setpoint_samples"]
        result["analog_setpoint_check"] = {
            "matching_samples": observed, "required_samples": report["samples"],
            "passed": observed == report["samples"] and observed > 0,
        }
    return result


def check_http_unavailable(report):
    windows = {"status": report["status_http_counts"]}
    for kind in ("history", "snapshot"):
        for route in report[f"{kind}_workload"]["routes"]:
            windows[f"{kind}/{route}"] = report[f"{kind}_http_counts"].get(route)
    checks = {}
    for route, window in windows.items():
        delta = (window or {}).get("delta") or {}
        responses = delta.get("response_count")
        unavailable = delta.get("unavailable_count")
        checks[route] = {
            "responses_observed": responses,
            "unavailable_observed": unavailable,
            "passed": responses is not None and responses > 0 and unavailable == 0,
        }
    return checks


def check_http_peaks(report, limits):
    checks = {}
    for (key, metric), maximum in limits.items():
        group, _, route = key.partition("/")
        if metric in HTTP_CLIENT_PEAK_FIELDS:
            observed_field, status_field, route_field = HTTP_CLIENT_PEAK_FIELDS[metric]
            coverage = report["http_client_read_coverage"].get(key, {})
            reads = coverage.get("reads", 0)
            observed = coverage.get(observed_field, 0)
            measured = report[f"{group}_workload"][route_field].get(route) if route else report[status_field]
            checks.setdefault(key, {})[metric] = {
                "measured": measured, "required_max": maximum, "reads": reads,
                observed_field: observed,
                "passed": reads > 0 and observed == reads and measured is not None and measured <= maximum,
            }
            continue
        peaks = report[f"{group}_http_peaks_since_boot"]
        window = report[f"{group}_http_counts"]
        if route:
            peaks = peaks.get(route, {})
            window = window.get(route)
            read_observed = (None if group == "preview" else
                             route in report[f"{group}_workload"]["response_peaks_bytes"])
        else:
            read_observed = report["samples"] > 0
        window = window or {}
        measured = peaks.get(f"max_{metric}")
        samples = window.get("samples", 0)
        responses = (window.get("delta") or {}).get("response_count")
        checks.setdefault(key, {})[metric] = {
            "measured": measured, "required_max": maximum, "samples_with_evidence": samples,
            "responses_observed": responses, "read_observed": read_observed,
            "passed": read_observed is not False and samples == report["samples"] and
            responses is not None and responses > 0 and measured is not None and measured <= maximum,
        }
    return checks


def check_workload_gaps(report, maximum, history_routes, snapshot_routes):
    checks = {}
    for kind, requested in (("history", history_routes), ("snapshot", snapshot_routes)):
        routes = requested or report[f"{kind}_workload"]["routes"]
        for route in routes:
            key = f"{kind}/{route}"
            measured = report["max_workload_route_gaps_s"].get(key)
            checks[key] = {"measured_s": measured, "required_max_s": maximum,
                           "passed": measured is not None and measured <= maximum}
    return checks


def workload_gap_checks(report, maximum=None, history_routes=None, snapshot_routes=None):
    planned = report["planned_route_gap_s"]
    checks = check_workload_gaps(report, planned, None, None) if planned is not None else {}
    if maximum is not None:
        extra = check_workload_gaps(report, maximum, history_routes, snapshot_routes)
        for route, check in extra.items():
            if route not in checks or maximum < checks[route]["required_max_s"]:
                checks[route] = check
    return checks


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("origin", nargs="?", help="Controller origin, such as http://192.168.1.115")
    parser.add_argument("--version", help="Expected installed firmware version")
    parser.add_argument("--cube-id", help="Require this controller ID per sample (recording or report)")
    parser.add_argument("--expect-elf-sha256", help="Require this ELF fingerprint per sample (recording or report)")
    parser.add_argument("--expect-boot-session", help="Require this boot session ID per sample (recording or report)")
    parser.add_argument("--expect-slot", choices=OTA_SLOTS,
                        help="Require this running OTA slot per sample (recording or report)")
    parser.add_argument("--expect-equipment-sha256", help="Pin the revision-inclusive equipment export SHA-256 on each equipment snapshot read")
    parser.add_argument("--expect-equipment-revision", type=int,
                        help="Require this equipment revision per sample (recording or report)")
    parser.add_argument("--min-configured-equipment", type=int,
                        help="Require this many configured auxiliary devices and enabled PWM ports per sample "
                             "(recording or report)")
    parser.add_argument("--min-automatic-rules", type=int,
                        help="Require this many rules on configured automatic devices and enabled automatic PWM ports "
                             "per sample (recording or report)")
    parser.add_argument("--min-valid-sensors", type=int,
                        help="Require this many physical sensors with a valid signal per sample (recording or report)")
    parser.add_argument("--require-sensor-source", action="append", metavar="SOURCE",
                        help="Require a valid signal from this exact physical source per sample (recording or report)")
    parser.add_argument("--output", type=Path, help="New JSON Lines file")
    parser.add_argument("--duration", type=int, default=86400, help="Seconds to observe")
    parser.add_argument("--interval", type=int, default=60, help="Seconds between reads")
    encoding_options = parser.add_mutually_exclusive_group()
    encoding_options.add_argument("--alternate-status-encoding", action="store_true",
                                  help="Alternate identity and deflate on successive status polls; require both in report mode")
    encoding_options.add_argument("--status-deflate", action="store_true", help="Request and require zlib-wrapped DEFLATE for status samples")
    parser.add_argument("--history-route", action="append", choices=HISTORY_ROUTES,
                        help="Rotate a history route during recording or require its coverage in a gap report")
    parser.add_argument("--history-series", nargs=2, metavar=("SOURCE", "SIGNAL"),
                        help="Read one series from selected aggregate and summary routes")
    parser.add_argument("--snapshot-route", action="append", choices=SNAPSHOT_ROUTES,
                        help="Rotate a download during recording or require its coverage in a gap report")
    parser.add_argument("--report", type=Path, help="Summarize a JSON Lines file without contacting the board")
    parser.add_argument("--interim", action="store_true",
                        help="Check the recorded portion of an open log without qualifying its duration")
    parser.add_argument("--require-completed-recording", action="store_true",
                        help="Require a completed healthy recording with all configured workload routes read")
    parser.add_argument("--max-interim-age-s", type=float, metavar="SECONDS",
                        help="Reject an open recording whose last record is older than this limit")
    parser.add_argument("--require-no-output-activity", action="store_true",
                        help="Require Pause and unchanged runtime and start counters on all seven ports between samples")
    parser.add_argument("--require-recorded-pause", action="store_true",
                        help="Require explicit Pause and seven zero output duties in each recorded status sample")
    parser.add_argument("--require-zero-analog-setpoints", action="store_true",
                        help="Require numeric zero setpoints on both Founder analog outputs in every status sample")
    parser.add_argument("--max-cutoff-lag-us", type=int, metavar="MICROSECONDS",
                        help="Require a measured timed digital deadline lag within this limit in an offline report")
    parser.add_argument("--require-no-timed-cutoffs", action="store_true",
                        help="Require a timed digital deadline counter in every sample, with zero new expirations")
    parser.add_argument("--require-clean-i2c-root-scans", action="store_true",
                        help="Require complete I2C counters, stable topology and completed scans without new faults")
    parser.add_argument("--max-sample-gap-s", type=float, metavar="SECONDS",
                        help="Limit the largest gap in status coverage, including the start and finish")
    parser.add_argument("--max-wall-clock-gap-s", type=float, metavar="SECONDS",
                        help="Limit gaps between recorder wall-clock timestamps in an offline report")
    parser.add_argument("--plan-route-gap-s", type=float, metavar="SECONDS",
                        help="Before capture, require room for timing jitter within the target per-route gap")
    parser.add_argument("--max-workload-route-gap-s", type=float, metavar="SECONDS",
                        help="Limit the largest gap in coverage of each workload route in an offline report")
    parser.add_argument("--require-no-http-unavailable", action="store_true",
                        help="Require observed HTTP counters with zero new 503s on every selected route")
    parser.add_argument("--require-no-control-send-failures", action="store_true",
                        help="Require observed control responses and zero new incomplete acknowledgments in every sample")
    parser.add_argument("--require-no-status-send-failures", action="store_true",
                        help="Require complete evidence of zero new controller-side HTTP status send failures")
    parser.add_argument("--require-no-route-send-failures", metavar="ROUTE", action="append", default=[],
                        help="Require zero new controller send failures on a history, snapshot or preview route")
    parser.add_argument("--max-http-peak", nargs=3, action="append", default=[],
                        metavar=("ROUTE", "METRIC", "LIMIT"),
                        help="Limit a firmware build_us, send_us or bytes peak since boot, or a client "
                             "read_ms peak during recording, on status, history/ROUTE or snapshot/ROUTE")
    parser.add_argument("--require-full-history-storage", action="store_true",
                        help="Require all four PSRAM history allocations on every memory snapshot (report)")
    parser.add_argument("--max-history-psram-bytes", type=int, metavar="BYTES",
                        help="Limit the fixed history PSRAM budget reported on every memory snapshot")
    parser.add_argument("--min-region-block", nargs=2, action="append", default=[], metavar=("REGION", "BYTES"),
                        help="Require a largest byte-addressable block floor on every memory snapshot (report)")
    parser.add_argument("--max-memory-drop-bytes", nargs=2, action="append", default=[],
                        metavar=("FIELD", "BYTES"),
                        help="Limit the decrease between the first and last five-sample memory medians")
    parser.add_argument("--max-loop-us", type=int, metavar="MICROSECONDS",
                        help="Require the controller's since-boot loop peak to stay within this limit")
    parser.add_argument("--max-loop-stage-us", nargs=2, action="append", default=[],
                        metavar=("STAGE", "MICROSECONDS"),
                        help="Limit a selected since-boot stage peak with recorded values in every sample")
    parser.add_argument("--require-no-history-omissions", action="append", choices=HISTORY_OMISSION_FIELDS, default=[],
                        help="Require captures and zero additional omitted samples in the selected tier (repeatable)")
    parser.add_argument("--require-history-sample-ages", action="store_true",
                        help="Require measured-age storage in every sample and advancing history in one boot")
    parser.add_argument("--max-history-capture-us", type=int, metavar="MICROSECONDS",
                        help="Limit the since-boot history capture peak and require a capture during the recording")
    parser.add_argument("--max-window-history-capture-us", type=int, metavar="MICROSECONDS",
                        help="Cap the peak duration of new history captures with evidence for every capture")
    parser.add_argument("--min-recorded-duration-s", type=int, metavar="SECONDS",
                        help="Require the completed recording to span this duration")
    parser.add_argument("--min-controller-uptime-advance-s", type=int, metavar="SECONDS",
                        help="Require this much controller uptime growth in one boot with complete sample evidence")
    parser.add_argument("--require-mqtt-connected", action="store_true",
                        help="Require at least one status with an active MQTT session in an offline report")
    parser.add_argument("--require-mqtt-tls-throughout", action="store_true",
                        help="Require TLS and an active MQTT connection in every status sample")
    parser.add_argument("--require-mqtt-connected-throughout", action="store_true",
                        help="Require an active MQTT session in every recorded status sample")
    parser.add_argument("--require-no-mqtt-reconnects", action="store_true",
                        help="Require one identified MQTT session throughout the sampled window")
    parser.add_argument("--require-full-mqtt-status", action="store_true",
                        help="Require status publishes during the report window without a compact status publish")
    parser.add_argument("--require-no-mqtt-publish-failures", action="store_true",
                        help="Require complete MQTT snapshot counters with zero new build, size or send failures")
    parser.add_argument("--require-no-mqtt-transport-failures", action="store_true",
                        help="Require zero new MQTT transport write failures or receive-limit disconnects")
    for option, field, units, help_text in MQTT_WORKER_LIMITS:
        parser.add_argument(option, dest=field, type=int, metavar=units,
                            help=f"{help_text} in an offline report")
    for kind in MQTT_PUBLISH_METRICS:
        parser.add_argument(f"--max-mqtt-{kind}-send-us", type=int, metavar="MICROSECONDS",
                            help=f"Limit the since-boot MQTT {kind} send peak and require a publish during the recording")
    for name in MEMORY_FLOORS:
        parser.add_argument(f"--min-{name.replace('_', '-')}-bytes", type=int, metavar="BYTES",
                            help=f"Require this {name.replace('_', ' ')} minimum in an offline report")
    args = parser.parse_args()
    if args.cube_id is not None and (not args.cube_id or args.cube_id != args.cube_id.strip()):
        parser.error("--cube-id requires a non-empty controller ID")
    if args.expect_elf_sha256 is not None:
        if not SHA256_HEX.fullmatch(args.expect_elf_sha256):
            parser.error("--expect-elf-sha256 must be 64 hexadecimal digits")
        args.expect_elf_sha256 = args.expect_elf_sha256.lower()
    if args.expect_boot_session is not None:
        args.expect_boot_session = args.expect_boot_session.lower()
        if not BOOT_SESSION_HEX.fullmatch(args.expect_boot_session):
            parser.error("--expect-boot-session must be 16 hexadecimal digits")
    if args.expect_equipment_revision is not None and not 0 <= args.expect_equipment_revision <= UINT32_MAX:
        parser.error("--expect-equipment-revision must be an unsigned 32-bit integer")
    if args.expect_equipment_sha256 is not None:
        if not SHA256_HEX.fullmatch(args.expect_equipment_sha256):
            parser.error("--expect-equipment-sha256 requires 64 hexadecimal digits")
        args.expect_equipment_sha256 = args.expect_equipment_sha256.lower()
        if not args.report and "equipment_configuration" not in (args.snapshot_route or ()):
            parser.error("--expect-equipment-sha256 needs --snapshot-route equipment_configuration")
    required_sources = list(dict.fromkeys(args.require_sensor_source or ()))
    if any(not source or source != source.strip() for source in required_sources):
        parser.error("--require-sensor-source requires a non-empty exact physical source ID")
    inventory_floors = {name: getattr(args, name) for name in INVENTORY_OPTIONS if getattr(args, name) is not None}
    if (args.min_configured_equipment is not None and
            not 0 <= args.min_configured_equipment <= FOUNDER_EQUIPMENT_SLOTS):
        parser.error(f"--min-configured-equipment requires a count from 0 through {FOUNDER_EQUIPMENT_SLOTS}")
    if args.min_valid_sensors is not None and args.min_valid_sensors < 0:
        parser.error("--min-valid-sensors requires a non-negative count")
    max_rules = FOUNDER_EQUIPMENT_SLOTS * FOUNDER_RULES_PER_SLOT
    if args.min_automatic_rules is not None and not 0 <= args.min_automatic_rules <= max_rules:
        parser.error(f"--min-automatic-rules requires a count from 0 through {max_rules}")
    floors = {name: getattr(args, f"min_{name}_bytes") for name in MEMORY_FLOORS}
    floors = {name: value for name, value in floors.items() if value is not None}
    if floors and not args.report:
        parser.error("Memory floors require --report")
    if any(value < 0 for value in floors.values()):
        parser.error("Memory floors must be non-negative byte counts")
    cutoff_limit = args.max_cutoff_lag_us
    if cutoff_limit is not None and (not args.report or cutoff_limit < 0):
        parser.error("Cutoff lag requires --report and a non-negative microsecond limit")
    if args.require_no_timed_cutoffs and not args.report:
        parser.error("Timed cutoff counter checks require --report")
    if args.require_clean_i2c_root_scans and not args.report:
        parser.error("I2C root scan checks require --report")
    sample_gap_limits = (
        (args.max_sample_gap_s, "max_sample_gap_s", "sample_gap_check", "Sample gap"),
        (args.max_wall_clock_gap_s, "max_wall_clock_gap_s", "wall_clock_gap_check", "Wall-clock gap"),
    )
    for limit, _, _, label in sample_gap_limits:
        if limit is not None and (not args.report or not 0 < limit < math.inf):
            parser.error(f"{label} requires --report and a finite positive limit in seconds")
    workload_gap_limit = args.max_workload_route_gap_s
    if workload_gap_limit is not None and (not args.report or not 0 < workload_gap_limit < math.inf):
        parser.error("Workload route gap requires --report and a finite positive limit in seconds")
    if args.require_no_http_unavailable and not args.report:
        parser.error("HTTP counter checks require --report")
    if args.require_no_output_activity and not args.report:
        parser.error("--require-no-output-activity needs --report")
    if args.require_history_sample_ages and not args.report:
        parser.error("--require-history-sample-ages requires --report")
    if args.require_no_history_omissions and not args.report:
        parser.error("--require-no-history-omissions needs --report")
    if args.require_no_status_send_failures and not args.report:
        parser.error("--require-no-status-send-failures requires --report")
    if args.require_no_control_send_failures and not args.report:
        parser.error("--require-no-control-send-failures requires --report")
    http_limits = {}
    for route in args.require_no_route_send_failures:
        if not args.report or route == "status" or route not in HTTP_REPORT_ROUTES:
            parser.error("--require-no-route-send-failures requires --report and a history, snapshot or preview route")
    for route, metric, raw_limit in args.max_http_peak:
        if route not in HTTP_REPORT_ROUTES or metric not in HTTP_PEAK_METRICS:
            parser.error("--max-http-peak requires a supported HTTP route and build_us, send_us, bytes, read_ms or read_bytes")
        if metric in HTTP_CLIENT_PEAK_FIELDS and route in HTTP_PREVIEW_ROUTES:
            parser.error(f"--max-http-peak {metric} requires a route read by the recorder")
        if (route, metric) in http_limits:
            parser.error("--max-http-peak requires distinct route and metric pairs")
        try:
            maximum = int(raw_limit)
        except ValueError:
            parser.error("--max-http-peak requires an integer limit")
        if not args.report or not 0 <= maximum < UINT32_MAX:
            parser.error("--max-http-peak requires --report and an unsigned limit below saturation")
        http_limits[route, metric] = maximum
    if args.require_recorded_pause and not args.report:
        parser.error("Recorded Pause evidence requires --report")
    loop_limit = args.max_loop_us
    if loop_limit is not None and (not args.report or not 0 <= loop_limit < UINT32_MAX):
        parser.error("Loop latency requires --report and an unsigned microsecond limit below saturation")
    if args.require_full_history_storage and not args.report:
        parser.error("--require-full-history-storage requires --report")
    history_budget_limit = args.max_history_psram_bytes
    if history_budget_limit is not None and (not args.report or not 0 < history_budget_limit <= UINT32_MAX):
        parser.error("--max-history-psram-bytes requires --report and a positive unsigned 32-bit byte count")
    region_floors = {}
    for region, raw_limit in args.min_region_block:
        if not args.report or region not in MEMORY_REGIONS or region in region_floors:
            parser.error("--min-region-block requires a report and a distinct internal_8bit or psram_8bit region")
        try:
            floor = int(raw_limit)
        except ValueError:
            parser.error("--min-region-block requires a byte count")
        if not 0 <= floor <= UINT32_MAX:
            parser.error("--min-region-block requires an unsigned 32-bit byte count")
        region_floors[region] = floor
    drop_limits = {}
    for field, raw_limit in args.max_memory_drop_bytes:
        if field not in MEMORY_CHANGE_FIELDS or field in drop_limits:
            parser.error(f"--max-memory-drop-bytes requires a distinct field from {', '.join(MEMORY_CHANGE_FIELDS)}")
        try:
            limit = int(raw_limit)
        except ValueError:
            parser.error("--max-memory-drop-bytes requires an integer byte limit")
        if not args.report or not 0 <= limit <= UINT32_MAX:
            parser.error("--max-memory-drop-bytes requires --report and an unsigned 32-bit byte limit")
        drop_limits[field] = limit
    stage_limits = {}
    for stage, raw_limit in args.max_loop_stage_us:
        if stage not in LOOP_STAGES or stage in stage_limits:
            parser.error(f"--max-loop-stage-us requires a distinct stage from {', '.join(LOOP_STAGES)}")
        try:
            limit = int(raw_limit)
        except ValueError:
            parser.error("--max-loop-stage-us requires an integer microsecond limit")
        if not args.report or not 0 <= limit < UINT32_MAX:
            parser.error("--max-loop-stage-us requires --report and an unsigned limit below saturation")
        stage_limits[stage] = limit
    capture_limit = args.max_history_capture_us
    window_capture_limit = args.max_window_history_capture_us
    for limit in (capture_limit, window_capture_limit):
        if limit is not None and (not args.report or not 0 <= limit < UINT32_MAX):
            parser.error("History capture latency requires --report and an unsigned microsecond limit below saturation")
    duration_floor = args.min_recorded_duration_s
    if duration_floor is not None and (not args.report or duration_floor <= 0):
        parser.error("Recorded duration requires --report and a positive minimum in seconds")
    uptime_floor = args.min_controller_uptime_advance_s
    if uptime_floor is not None and (not args.report or uptime_floor <= 0):
        parser.error("Controller uptime advance requires --report and a positive minimum in seconds")
    if args.interim and (not args.report or duration_floor is not None):
        parser.error("--interim requires --report and cannot qualify a completed duration")
    if args.require_completed_recording and (not args.report or args.interim):
        parser.error("--require-completed-recording requires a final --report")
    interim_age_limit = args.max_interim_age_s
    if interim_age_limit is not None and (not args.interim or not 0 < interim_age_limit < math.inf):
        parser.error("--max-interim-age-s requires --interim and a finite positive limit")
    mqtt_limits = []
    for option, field, _, _ in MQTT_WORKER_LIMITS:
        limit = getattr(args, field)
        if limit is None:
            continue
        if not args.report or not 0 <= limit < UINT32_MAX:
            parser.error(f"{option} requires --report and an unsigned limit below saturation")
        mqtt_limits.append((field, limit, option.startswith("--min-")))
    publish_limits = {}
    for kind in MQTT_PUBLISH_METRICS:
        limit = getattr(args, f"max_mqtt_{kind}_send_us")
        if limit is not None:
            if not args.report or not 0 <= limit < UINT32_MAX:
                parser.error(f"--max-mqtt-{kind}-send-us requires --report and an unsigned limit below saturation")
            publish_limits[kind] = limit
    if args.require_mqtt_connected and not args.report:
        parser.error("--require-mqtt-connected requires --report")
    if args.require_mqtt_tls_throughout and not args.report:
        parser.error("--require-mqtt-tls-throughout requires --report")
    if args.require_mqtt_connected_throughout and not args.report:
        parser.error("--require-mqtt-connected-throughout requires --report")
    if args.require_no_mqtt_reconnects and not args.report:
        parser.error("--require-no-mqtt-reconnects requires --report")
    if args.require_full_mqtt_status and not args.report:
        parser.error("--require-full-mqtt-status requires --report")
    if args.require_no_mqtt_publish_failures and not args.report:
        parser.error("--require-no-mqtt-publish-failures requires --report")
    if args.require_no_mqtt_transport_failures and not args.report:
        parser.error("--require-no-mqtt-transport-failures requires --report")
    if args.plan_route_gap_s is not None and (args.report or not 0 < args.plan_route_gap_s < math.inf):
        parser.error("--plan-route-gap-s requires a recording and a finite positive target")
    if args.report:
        if args.origin or args.version or args.output or args.history_series:
            parser.error("--report does not take recording options")
        if (args.history_route or args.snapshot_route) and workload_gap_limit is None:
            parser.error("Workload routes in a report require --max-workload-route-gap-s")
        identity = {
            "cube_id": args.cube_id,
            "firmware_elf_sha256": args.expect_elf_sha256,
            "boot_session_id": args.expect_boot_session,
            "running_slot": args.expect_slot,
            "equipment_revision": args.expect_equipment_revision,
        }
        identity = {field: value for field, value in identity.items() if value is not None}
        try:
            report = summarize(args.report, required_sources, identity, interim=args.interim)
        except (OSError, ValueError, KeyError) as error:
            parser.error(str(error))
        required_checks = [check["passed"] for group in ("required_sensor_source_checks", "controller_identity_checks")
                           for check in report[group].values()]
        if args.alternate_status_encoding or report["requested_status_encoding"] == "alternating":
            evidence = report["alternating_status"]
            passed = bool(evidence and evidence["order_and_measurements_complete"] and
                          all(side["samples"] > 0 for side in evidence["modes"].values()) and
                          isinstance(report["boot_session_id"], str) and BOOT_SESSION_HEX.fullmatch(report["boot_session_id"]) and
                          isinstance(report["firmware_elf_sha256"], str) and SHA256_HEX.fullmatch(report["firmware_elf_sha256"]) and
                          report["controller_uptime"]["samples_with_evidence"] == report["samples"] and
                          (report["controller_uptime"]["advance_s"] or 0) > 0 and
                          not report["changed_fixture_fields"] and not report["uptime_discontinuities"])
            report["alternating_status_check"] = {"passed": passed}
            required_checks.append(passed)
        if args.status_deflate or report["requested_status_encoding"] == "deflate":
            samples = report["samples"]
            passed = samples > 0 and report["status_transfer"]["samples_by_encoding"] == {"deflate": samples}
            report["status_deflate_check"] = {"passed": passed, "samples": samples}
            required_checks.append(passed)
        recorded_digest = report["expected_equipment_sha256"]
        expected_digest = args.expect_equipment_sha256 or recorded_digest
        if expected_digest is not None:
            evidence = report["equipment_digest_evidence"]
            passed = (evidence["stable"] and evidence["first"] == expected_digest and
                      (recorded_digest is None or recorded_digest == expected_digest))
            report["equipment_digest_check"] = {"expected": expected_digest, "passed": passed}
            required_checks.append(passed)
        if interim_age_limit is not None and report["terminal_record"] is None:
            last_record = parse_timestamp(report["last_record_at_utc"])
            age = (datetime.now(timezone.utc) - last_record).total_seconds() if last_record is not None else None
            report["interim_age_check"] = {
                "age_s": round(age, 2) if age is not None else None,
                "required_max_s": interim_age_limit,
                "passed": age is not None and 0 <= age <= interim_age_limit,
            }
            required_checks.append(report["interim_age_check"]["passed"])
        if args.require_full_history_storage or history_budget_limit is not None:
            reads = report["byte_addressable_memory"]["reads"]
            sizes = report["fixed_history_storage"]
            covered = reads > 0 and reads == sizes["samples"]
            if args.require_full_history_storage:
                passed = covered and reads == sizes["fully_allocated_samples"]
                report["history_storage_check"] = {"required_reads": reads, **sizes, "passed": passed}
                required_checks.append(passed)
            if history_budget_limit is not None:
                observed = sizes["max_psram_budget_bytes"]
                passed = covered and observed is not None and observed <= history_budget_limit
                report["history_psram_budget_check"] = {"required_reads": reads, "samples": sizes["samples"],
                    "max_bytes": observed, "required_max_bytes": history_budget_limit, "passed": passed}
                required_checks.append(passed)
        if region_floors:
            memory = report["byte_addressable_memory"]
            checks = {}
            for region, floor in region_floors.items():
                observed = memory["regions"].get(region, {}).get("min_largest_block_bytes")
                passed = (memory["snapshots"] > 0 and memory["reads"] == memory["snapshots"] and
                          observed is not None and observed >= floor)
                checks[region] = {"required_bytes": floor, "minimum_bytes": observed, "passed": passed}
                required_checks.append(passed)
            report["memory_region_checks"] = checks
        if args.require_no_output_activity:
            samples = report["samples"]
            uptime = report["controller_uptime"]
            same_boot = uptime["samples_with_evidence"] == samples and uptime["advance_s"] is not None and uptime["advance_s"] > 0
            ports = {port: bool(window and window["samples"] == samples and
                                window["delta"] == {"on_ms": 0, "starts": 0})
                     for port, window in report["output_command_usage"].items()}
            identity_fields = {"cube_id", "firmware_elf_sha256", "running_slot", "equipment_revision"}
            unchanged_fixture = not identity_fields.intersection(report["changed_fixture_fields"])
            passed = same_boot and unchanged_fixture and report["paused_output_samples"] == samples and all(ports.values())
            report["output_activity_check"] = {
                "unchanged_ports": ports, "single_boot": same_boot, "unchanged_fixture": unchanged_fixture,
                "passed": passed,
            }
            required_checks.append(passed)
        if args.require_recorded_pause:
            observed = report["paused_output_samples"]
            report["paused_output_check"] = {
                "matching_samples": observed, "required_samples": report["samples"],
                "passed": observed == report["samples"] and observed > 0,
            }
            required_checks.append(report["paused_output_check"]["passed"])
        fixture_checks = bench_fixture_checks(report, inventory_floors, args.require_zero_analog_setpoints)
        report.update(fixture_checks)
        if "analog_setpoint_check" in fixture_checks:
            required_checks.append(fixture_checks["analog_setpoint_check"]["passed"])
        if "inventory_floors_passed" in fixture_checks:
            required_checks.append(fixture_checks["inventory_floors_passed"])
        if floors:
            checks = check_memory_floors(report, floors)
            report["memory_floor_checks"] = checks
            report["memory_floors_passed"] = all(check["passed"] for check in checks.values())
            required_checks.append(report["memory_floors_passed"])
        if drop_limits:
            checks = {}
            for field, limit in drop_limits.items():
                change = report["memory_change_bytes"].get(field, {}).get("change")
                checks[field] = {"median_change_bytes": change, "max_drop_bytes": limit,
                                 "passed": change is not None and change >= -limit}
            report["memory_drop_checks"] = checks
            required_checks.extend(check["passed"] for check in checks.values())
        if cutoff_limit is not None:
            measured = report["timed_digital_cutoff_peak_since_boot_us"]
            report["cutoff_lag_check"] = {
                "measured_us": measured, "required_max_us": cutoff_limit,
                "passed": measured is not None and measured < UINT32_MAX and measured <= cutoff_limit,
            }
            required_checks.append(report["cutoff_lag_check"]["passed"])
        if args.require_no_timed_cutoffs:
            counts = report["timed_digital_cutoff_counts"] or {}
            observed = counts.get("samples", 0)
            new_expirations = (counts.get("delta") or {}).get("deadline_count")
            report["timed_cutoff_count_check"] = {
                "samples_with_counter": observed, "new_expirations": new_expirations,
                "passed": observed == report["samples"] and new_expirations == 0,
            }
            required_checks.append(report["timed_cutoff_count_check"]["passed"])
        if args.require_clean_i2c_root_scans:
            counts = report["i2c_root_scan_counts"] or {}
            observed = counts.get("samples", 0)
            delta = counts.get("delta")
            states = report["i2c_mux_states"]
            report["i2c_root_scan_check"] = {
                "samples_with_counters": observed, "mux_states": states, "observed_deltas": delta,
                "passed": observed == report["samples"] and states in (["absent"], ["available"]) and
                delta is not None and delta["completed_count"] > 0 and
                delta["scope_failure_count"] == delta["transport_failure_count"] == 0,
            }
            required_checks.append(report["i2c_root_scan_check"]["passed"])
        for limit, field, name, _ in sample_gap_limits:
            if limit is None:
                continue
            measured = report[field]
            report[name] = {
                "measured_s": measured, "required_max_s": limit,
                "passed": measured is not None and 0 <= measured <= limit,
            }
            required_checks.append(report[name]["passed"])
        if workload_gap_limit is not None or report["planned_route_gap_s"] is not None:
            checks = workload_gap_checks(report, workload_gap_limit, args.history_route, args.snapshot_route)
            report["workload_route_gap_checks"] = checks
            report["workload_route_gaps_passed"] = bool(checks) and all(check["passed"] for check in checks.values())
            required_checks.append(report["workload_route_gaps_passed"])
        if args.require_no_http_unavailable:
            checks = check_http_unavailable(report)
            report["http_unavailable_checks"] = checks
            report["http_unavailable_checks_passed"] = all(check["passed"] for check in checks.values())
            required_checks.append(report["http_unavailable_checks_passed"])
        if args.require_no_control_send_failures:
            window = report["control_http_send_counts"] or {}
            delta = window.get("delta") or {}
            responses, failures = delta.get("response_count"), delta.get("send_failure_count")
            samples = window.get("samples", 0)
            passed = samples == report["samples"] and bool(responses) and failures == 0
            report["control_http_send_check"] = {
                "responses_observed": responses, "new_failures": failures,
                "samples_with_counters": samples, "passed": passed,
            }
            required_checks.append(passed)
        if args.require_no_status_send_failures:
            window = report["status_http_send_failure_counts"] or {}
            failed_sends = (window.get("delta") or {}).get(STATUS_SEND_FAILURE_FIELD)
            samples = window.get("samples", 0)
            report["status_http_send_failure_check"] = {
                "failures_observed": failed_sends, "samples_with_counter": samples,
                "passed": samples == report["samples"] and failed_sends == 0,
            }
            required_checks.append(report["status_http_send_failure_check"]["passed"])
        if args.require_no_route_send_failures:
            checks = {}
            for key in args.require_no_route_send_failures:
                group, _, route = key.partition("/")
                counts = report["route_http_send_failure_counts"].get(key, {})
                samples = counts.get("samples", 0)
                delta = counts.get("delta") or {}
                observed = (None if group == "preview" else
                            route in report[f"{group}_workload"]["response_peaks_bytes"])
                failures = delta.get("send_failure_count")
                responses = delta.get("response_count", 0)
                checks[key] = {"new_failures": failures, "samples_with_counter": samples,
                               "responses_observed": responses, "read_observed": observed,
                               "passed": samples == report["samples"] and observed is not False and
                               responses > 0 and failures == 0}
            report["route_http_send_failure_checks"] = checks
            required_checks.extend(check["passed"] for check in checks.values())
        if http_limits:
            checks = check_http_peaks(report, http_limits)
            report["http_peak_checks"] = checks
            required_checks.extend(check["passed"] for metrics in checks.values() for check in metrics.values())
        if loop_limit is not None:
            measured = (report["loop_peak"] or {}).get("max_us")
            observed = report["loop_timing_samples"]
            report["loop_peak_check"] = {
                "measured_us": measured, "required_max_us": loop_limit, "samples_with_value": observed,
                "passed": observed == report["samples"] and measured is not None and measured <= loop_limit,
            }
            required_checks.append(report["loop_peak_check"]["passed"])
        if stage_limits:
            checks = {}
            for stage, limit in stage_limits.items():
                measured = report["max_stage_us"].get(stage)
                observed = report["loop_stage_samples"].get(stage, 0)
                checks[stage] = {
                    "measured_us": measured, "required_max_us": limit, "samples_with_value": observed,
                    "passed": observed == report["samples"] and measured is not None and measured <= limit,
                }
            report["loop_stage_checks"] = checks
            required_checks.extend(check["passed"] for check in checks.values())
        if capture_limit is not None:
            counts = report["history_capture_counts"] or {}
            measured = report["history_capture_peak_us"]
            captured = (counts.get("delta") or {}).get("capture_count", 0)
            report["history_capture_check"] = {
                "measured_us": measured, "required_max_us": capture_limit, "captures_observed": captured,
                "passed": counts.get("samples") == report["samples"] and captured > 0 and
                measured is not None and measured <= capture_limit,
            }
            required_checks.append(report["history_capture_check"]["passed"])
        if args.require_history_sample_ages:
            storage = report["history_sample_age_storage"]
            timing = report["history_capture_counts"] or {}
            captured = (timing.get("delta") or {}).get("capture_count", 0)
            uptime = report["controller_uptime"]
            passed = (report["samples"] >= 2 and storage["allocated_samples"] == report["samples"] and
                      uptime["samples_with_evidence"] == report["samples"] and (uptime["advance_s"] or 0) > 0 and captured > 0)
            report["history_sample_age_check"] = {**storage, "captures_observed": captured, "passed": passed}
            required_checks.append(passed)
        if args.require_no_history_omissions:
            checks = {}
            for tier in args.require_no_history_omissions:
                counts = report["history_omission_counts"][tier] or {}
                delta = counts.get("delta") or {}
                captured, omitted = delta.get("capture_count"), delta.get(HISTORY_OMISSION_FIELDS[tier])
                passed = (counts.get("samples") == report["samples"] and
                          captured is not None and captured > 0 and omitted == 0)
                checks[tier] = {"captures_observed": captured, "omitted_samples_observed": omitted, "passed": passed}
                required_checks.append(passed)
            report["history_omission_checks"] = checks
        if window_capture_limit is not None:
            peak = report["history_capture_window_peak_us"]
            report["history_capture_window_check"] = {
                "measured_us": peak, "required_max_us": window_capture_limit,
                "passed": peak is not None and peak <= window_capture_limit,
            }
            required_checks.append(report["history_capture_window_check"]["passed"])
        if duration_floor is not None:
            recorded = report["recorded_duration_s"]
            report["recorded_duration_check"] = {
                "recorded_s": recorded, "required_min_s": duration_floor,
                "passed": report["complete"] and recorded >= duration_floor,
            }
            required_checks.append(report["recorded_duration_check"]["passed"])
        if uptime_floor is not None:
            uptime = report["controller_uptime"]
            advance = uptime["advance_s"]
            report["controller_uptime_check"] = {
                **uptime, "required_min_s": uptime_floor,
                "passed": uptime["samples_with_evidence"] == report["samples"] and
                advance is not None and advance >= uptime_floor,
            }
            required_checks.append(report["controller_uptime_check"]["passed"])
        mqtt_checks = {}
        for field, limit, minimum in mqtt_limits:
            measured = report[field]
            within_limit = measured is not None and measured < UINT32_MAX
            if within_limit:
                within_limit = measured >= limit if minimum else measured <= limit
            mqtt_checks[field] = {
                "measured": measured, "required_min" if minimum else "required_max": limit,
                "passed": within_limit,
            }
        for kind, limit in publish_limits.items():
            field, timing = MQTT_PUBLISH_METRICS[kind]
            counts = report["mqtt_snapshot_publish_counts"][kind] or {}
            observed = (counts.get("delta") or {}).get(field, 0)
            measured = report[f"{timing}_peaks_since_boot"].get("max_send_us")
            mqtt_checks[f"{kind}_publish"] = {
                "measured_us": measured, "required_max_us": limit, "publishes_observed": observed,
                "samples_with_evidence": counts.get("samples", 0),
                "passed": counts.get("samples") == report["samples"] and observed > 0 and
                measured is not None and measured <= limit,
            }
        if args.require_full_mqtt_status:
            field = MQTT_PUBLISH_METRICS["status"][0]
            total = report["mqtt_snapshot_publish_counts"]["status"] or {}
            compact = report["mqtt_compact_status_counts"] or {}
            total_delta = (total.get("delta") or {}).get(field)
            compact_delta = (compact.get("delta") or {}).get(MQTT_COMPACT_STATUS_COUNT)
            mqtt_checks["full_status_publish"] = {
                "publishes_observed": total_delta,
                "compact_publishes_observed": compact_delta,
                "passed": total.get("samples") == compact.get("samples") == report["samples"] and
                total_delta is not None and total_delta > 0 and compact_delta == 0,
            }
        if args.require_no_mqtt_publish_failures:
            for kind, (_, timing) in MQTT_PUBLISH_METRICS.items():
                counts = report[f"{timing}_counts"] or {}
                delta = counts.get("delta")
                observed = counts.get("samples", 0)
                mqtt_checks[f"{kind}_publish_failures"] = {
                    "observed_deltas": delta, "samples_with_counters": observed,
                    "passed": observed == report["samples"] and delta is not None and not any(delta.values()),
                }
        if args.require_no_mqtt_transport_failures:
            for group, field in (
                ("mqtt_transport_counts", "transport_write_failures"),
                ("mqtt_service_counts", "receive_budget_disconnects"),
                ("mqtt_receive_frame_counts", "receive_frame_disconnects"),
            ):
                counts = report[group] or {}
                observed = counts.get("samples", 0)
                delta = (counts.get("delta") or {}).get(field)
                mqtt_checks[field] = {
                    "new_failures": delta, "samples_with_counter": observed,
                    "passed": observed == report["samples"] and delta == 0,
                }
        if args.require_mqtt_connected:
            observed = report["mqtt_connected_samples"]
            mqtt_checks["connected"] = {"samples_connected": observed, "passed": observed > 0}
        if args.require_mqtt_tls_throughout:
            observed = report["mqtt_tls_connected_samples"]
            mqtt_checks["tls_throughout"] = {"samples_tls_connected": observed, "samples": report["samples"],
                                            "passed": observed > 0 and observed == report["samples"]}
        if args.require_mqtt_connected_throughout:
            observed = report["mqtt_connected_samples"]
            sampled = report["samples"]
            mqtt_checks["connected_throughout"] = {
                "samples_connected": observed, "samples_required": sampled,
                "passed": observed == sampled and sampled > 0,
            }
        if args.require_no_mqtt_reconnects:
            counts = report["mqtt_session_counts"] or {}
            initial = (counts.get("first") or {}).get("mqtt_session_count", 0)
            delta = (counts.get("delta") or {}).get("mqtt_session_count")
            counted = counts.get("samples", 0)
            connected = report["mqtt_connected_samples"]
            mqtt_checks["no_reconnects"] = {
                "new_sessions": delta, "samples_with_counter": counted, "samples_connected": connected,
                "passed": initial > 0 and delta == 0 and counted == connected == report["samples"],
            }
        if mqtt_checks:
            report["mqtt_checks"] = mqtt_checks
            required_checks.extend(check["passed"] for check in mqtt_checks.values())
        status_passed = report.get("interim_status_checks_passed", report["status_checks_passed"])
        checks_passed = all(required_checks) and status_passed and report["workload_checks_passed"]
        print(json.dumps(report, indent=2))
        return int((args.interim or args.require_completed_recording or bool(required_checks)) and not checks_passed)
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
    if "sensor_series" in history_routes and not args.history_series:
        parser.error("The sensor_series workload requires --history-series SOURCE SIGNAL")
    if "summary" in history_routes and not args.history_series:
        parser.error("The summary workload requires --history-series SOURCE SIGNAL")
    if args.history_series and not any(route != "live" for route in history_routes):
        parser.error("--history-series requires an aggregate, summary or sensor_series route")
    series_query = ""
    summary_query = ""
    if args.history_series:
        source, signal = args.history_series
        series_query = "?" + urlencode({"source": source, "signal": signal})
        summary_query = series_query + "&" + urlencode({"minutes": SUMMARY_WINDOW_MINUTES})
    base_url = args.origin.rstrip("/")
    url = base_url + STATUS_PATH
    history_queries = {"live": "", "summary": summary_query, "sensor_series": series_query + "&sample_ages=1&identity=1"}
    workload = [("history_request", route, HISTORY_PATHS[route] + history_queries.get(route, series_query))
                for route in history_routes]
    workload.extend(("snapshot_request", route, SNAPSHOT_PATHS[route]) for route in snapshot_routes)
    if args.plan_route_gap_s is not None:
        if not workload:
            parser.error("--plan-route-gap-s requires a history or snapshot route")
        rotation_s = args.interval * len(workload)
        if rotation_s >= args.plan_route_gap_s:
            parser.error(f"{len(workload)} routes at {args.interval} s give a nominal {rotation_s} s rotation. "
                         f"The {args.plan_route_gap_s:g} s target needs a shorter rotation to allow jitter.")
    get = build_opener(NoRedirect()).open
    workload_index = 0
    equipment_digest_observed = False
    started = time.monotonic()
    continuity = IdentityContinuity()
    baseline_uptime = None
    previous_uptime = None
    restarts_or_stalls = 0
    failures = 0
    samples = 0

    requested_encoding = "alternating" if args.alternate_status_encoding else ("deflate" if args.status_deflate else "identity")
    status_attempt = 0
    with recording_output(args.output, started) as record:
        record(type="start", status_encoding=requested_encoding, firmware=args.version, duration_s=args.duration, interval_s=args.interval,
               history_routes=history_routes, history_series=args.history_series, snapshot_routes=snapshot_routes,
               planned_route_gap_s=args.plan_route_gap_s,
               expected_cube_id=args.cube_id, min_configured_equipment=args.min_configured_equipment,
               min_valid_sensors=args.min_valid_sensors, min_automatic_rules=args.min_automatic_rules,
               required_sensor_sources=required_sources,
               require_zero_analog_setpoints=args.require_zero_analog_setpoints,
               expected_elf_sha256=args.expect_elf_sha256,
               expected_boot_session_id=args.expect_boot_session,
               expected_slot=args.expect_slot, expected_equipment_revision=args.expect_equipment_revision,
               expected_equipment_sha256=args.expect_equipment_sha256)
        while True:
            deflate = args.status_deflate or (args.alternate_status_encoding and status_attempt % 2 == 1)
            status_encoding = "deflate" if deflate else "identity"
            status_attempt += 1
            status_started = time.monotonic()
            elapsed = status_started - started
            http_status = {}
            try:
                status, status_bytes, decoded_bytes, encode_evidence = read_status(get, url, deflate, http_status)
                status_read_ms = round((time.monotonic() - status_started) * 1000)
                identity = status.get("cube_id")
                if not isinstance(identity, str) or not identity or identity != identity.strip():
                    record(type="aborted", elapsed_s=round(elapsed, 2), reason="invalid_controller_identity")
                    return 2
                duties = reported_output_duties(status)
                if ((args.cube_id is not None and identity != args.cube_id) or status["firmware_version"] != args.version or
                        status["rest_mode"]["enabled"] is not True or
                        not all_output_duties_zero(duties)):
                    record(type="aborted", elapsed_s=round(elapsed, 2), reason="controller_state_changed")
                    return 2
                analog_setpoints = reported_analog_setpoints(status)
                if (args.require_zero_analog_setpoints and
                        not exact_zero_readings(analog_setpoints, FOUNDER_ANALOG_OUTPUT_IDS)):
                    record(type="aborted", elapsed_s=round(elapsed, 2), reason="analog_setpoint_nonzero_or_unavailable",
                           analog_setpoints_v=analog_setpoints)
                    return 2
                equipment_revision = status.get("equipment_revision")
                if type(equipment_revision) is not int or not 0 <= equipment_revision <= UINT32_MAX:
                    record(type="aborted", elapsed_s=round(elapsed, 2), reason="equipment_revision_unavailable")
                    return 2
                elf_sha256 = status.get("firmware_elf_sha256")
                if "firmware_elf_sha256" in status:
                    if not isinstance(elf_sha256, str) or not SHA256_HEX.fullmatch(elf_sha256):
                        record(type="aborted", elapsed_s=round(elapsed, 2), reason="invalid_firmware_build")
                        return 2
                    elf_sha256 = elf_sha256.lower()
                ota = status.get("firmware_ota")
                slot = ota.get("running_slot") if isinstance(ota, dict) else None
                running_slot = slot if slot in OTA_SLOTS else None
                for observed, expected, reason in (
                    (equipment_revision, args.expect_equipment_revision, "equipment_revision_mismatch"),
                    (elf_sha256, args.expect_elf_sha256, "firmware_build_mismatch"),
                    (running_slot, args.expect_slot, "ota_slot_mismatch"),
                ):
                    if expected is not None and observed != expected:
                        record(type="aborted", elapsed_s=round(elapsed, 2), reason=reason,
                               expected=expected, observed=observed)
                        return 2
                boot_session_id = status.get("boot_session_id")
                if "boot_session_id" in status and (not isinstance(boot_session_id, str) or
                        not BOOT_SESSION_HEX.fullmatch(boot_session_id)):
                    record(type="aborted", elapsed_s=round(elapsed, 2), reason="invalid_boot_session")
                    return 2
                if args.expect_boot_session is not None and boot_session_id != args.expect_boot_session:
                    record(type="aborted", elapsed_s=round(elapsed, 2), reason="boot_session_mismatch",
                           expected=args.expect_boot_session, observed=boot_session_id)
                    return 2
                sample_identity = dict(cube_id=identity, equipment_revision=equipment_revision,
                                       firmware_elf_sha256=elf_sha256, boot_session_id=boot_session_id,
                                       running_slot=running_slot)
                continuity.observe(sample_identity)
                if continuity.failure_reason:
                    details = {}
                    if continuity.failure_reason == "equipment_revision_changed":
                        details = dict(expected_revision=continuity.baseline["equipment_revision"],
                                       equipment_revision=equipment_revision)
                    record(type="aborted", elapsed_s=round(elapsed, 2), reason=continuity.failure_reason, **details)
                    return 2
                equipment_count, rule_count = equipment_inventory(status)
                valid_devices = [device for device in status["devices"]
                                 if any(signal["valid"] is True for signal in device["signals"])]
                valid_sensor_count = len(valid_devices)
                valid_sensor_sources = {device["source"] for device in valid_devices
                                        if isinstance(device.get("source"), str) and device["source"]}
                equipment_below_minimum = args.min_configured_equipment is not None and (
                    equipment_count is None or equipment_count < args.min_configured_equipment)
                sensors_below_minimum = (args.min_valid_sensors is not None and
                                         valid_sensor_count < args.min_valid_sensors)
                rules_below_minimum = args.min_automatic_rules is not None and (
                    rule_count is None or rule_count < args.min_automatic_rules)
                if equipment_below_minimum or sensors_below_minimum or rules_below_minimum:
                    record(type="aborted", elapsed_s=round(elapsed, 2), reason="inventory_below_requirement",
                           configured_equipment_count=equipment_count, automatic_rule_count=rule_count,
                           valid_sensor_count=valid_sensor_count,
                           sensor_stop=sensor_stop_evidence(status, required_sources))
                    return 2
                missing_sources = [source for source in required_sources if source not in valid_sensor_sources]
                if missing_sources:
                    record(type="aborted", elapsed_s=round(elapsed, 2), reason="required_sensor_source_unavailable",
                           missing_sensor_sources=missing_sources,
                           sensor_stop=sensor_stop_evidence(status, required_sources))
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
                mqtt_status = status.get("mqtt")
                if not isinstance(mqtt_status, dict):
                    mqtt_status = {}
                broker_lookup = uint32_fields(mqtt_status, MQTT_LOOKUP_FIELDS)
                if type(mqtt_status.get("broker_lookup_pending")) is bool:
                    broker_lookup["broker_lookup_pending"] = mqtt_status["broker_lookup_pending"]
                tcp_connect = uint32_fields(mqtt_status, MQTT_TCP_FIELDS)
                tls = None
                if type(mqtt_status.get("tls")) is bool:
                    tls = {"enabled": mqtt_status["tls"]}
                    if tls["enabled"]:
                        tls.update(uint32_fields(mqtt_status, MQTT_TLS_FIELDS))
                for flag in MQTT_TCP_FLAGS:
                    if type(mqtt_status.get(flag)) is bool:
                        tcp_connect[flag] = mqtt_status[flag]
                status_send_failures = uint32_fields(status, (STATUS_SEND_FAILURE_FIELD,))
                record(type="sample", wifi_rssi_dbm=wifi_rssi(status.get("wifi_rssi_dbm")), elapsed_s=round(elapsed, 2), uptime_s=uptime, read_ms=status_read_ms,
                       bytes=status_bytes, decoded_bytes=decoded_bytes, content_encoding=status_encoding, **encode_evidence,
                       **sample_identity,
                       paused=status["rest_mode"]["enabled"], output_duties=duties,
                       analog_setpoints_v=analog_setpoints, output_command_usage=reported_output_usage(status),
                       healthy=status["healthy"], warning=status["warning"],
                       reset_reason=status.get("reset_reason"), free_heap=status.get("free_heap"),
                       minimum_free_heap=status.get("minimum_free_heap"),
                       minimum_free_loop_stack=status.get("minimum_free_loop_stack"),
                       largest_free_heap_block=status.get("largest_free_heap_block"),
                       free_psram=status.get("free_psram"),
                       minimum_free_psram=status.get("minimum_free_psram"),
                       largest_free_psram_block=status.get("largest_free_psram_block"),
                       loop_timing=status.get("loop_timing"),
                       history_capture_timing=history_capture_timing(status.get("history_capture_timing")),
                       timed_digital_cutoff=cutoff_timing(status.get("timed_digital_cutoff")),
                       i2c_root_scan=i2c_root_scan(status.get("i2c_root_scan")),
                       mqtt_last_connect_ms=mqtt_status.get("last_connect_ms"),
                       mqtt_max_connect_ms=mqtt_status.get("max_connect_ms"),
                       mqtt_connected=mqtt_status.get("connected") if type(mqtt_status.get("connected")) is bool else None,
                       mqtt_session_count=uint32_fields(mqtt_status, ("session_count",)).get("session_count"),
                       mqtt_broker_lookup=broker_lookup or None,
                       mqtt_tcp_connect=tcp_connect or None,
                       mqtt_tls=tls,
                       mqtt_last_service_us=mqtt_status.get("last_service_us"),
                       mqtt_max_service_us=mqtt_status.get("max_service_us"),
                       mqtt_service_counts=uint32_fields(mqtt_status, MQTT_SERVICE_COUNT_FIELDS) or None,
                       mqtt_receive_frame_counts=uint32_fields(mqtt_status, MQTT_RECEIVE_FRAME_COUNT_FIELDS) or None,
                       mqtt_transport_counts=uint32_fields(mqtt_status, MQTT_TRANSPORT_COUNT_FIELDS) or None,
                       mqtt_telemetry_timing=mqtt_telemetry_timing(mqtt_status.get("telemetry_timing")),
                       mqtt_telemetry_counts=mqtt_telemetry_counts(mqtt_status),
                       mqtt_snapshot_publish_counts=uint32_fields(
                           mqtt_status, (MQTT_COMPACT_STATUS_COUNT,
                                         *(field for field, _ in MQTT_PUBLISH_METRICS.values()))) or None,
                       mqtt_virtual_telemetry=mqtt_virtual_telemetry(mqtt_status),
                       dashboard_http_timing=dashboard_timing(status.get("dashboard_http_timing")),
                       http_input=http_input_timing(status.get("http_input")),
                       status_http_timing=http_timing(status.get("status_http_timing")),
                       status_http_send_failures=status_send_failures.get(STATUS_SEND_FAILURE_FIELD),
                       last_status_write_failure=status_write_failure(status.get("last_status_write_failure")),
                       control_http_timing=control_http_timing(status.get("control_http_timing")),
                       untouched_http_routes=untouched_http_routes(status, history_routes, snapshot_routes),
                       history_http_timing=route_timings(status.get("history_http_timing"), HISTORY_ROUTES),
                       preview_http_timing=route_timings(status.get("preview_http_timing"), PREVIEW_ROUTES),
                       snapshot_http_timing=route_timings(status.get("snapshot_http_timing"), SNAPSHOT_ROUTES),
                       configured_equipment_count=equipment_count, automatic_rule_count=rule_count,
                       valid_sensor_count=valid_sensor_count, valid_sensor_sources=sorted(valid_sensor_sources))
                samples += 1
            except (OSError, HTTPException, ValueError, KeyError, TypeError) as error:
                failures += 1
                if isinstance(error, HTTPError):
                    http_status["status"] = error.code
                    error.close()
                if isinstance(error, ResponseBodyError):
                    http_status.update(error.measurements)
                    reason = str(error)
                else:
                    reason = type(error).__name__
                    http_status.update(transport_evidence(error))
                record(type="error", elapsed_s=round(elapsed, 2), reason=reason, requested_encoding=status_encoding,
                       read_ms=round((time.monotonic() - status_started) * 1000), **http_status)
                if samples == 0:
                    record(type="aborted", elapsed_s=round(elapsed, 2), reason="initial_status_unavailable")
                    return 2
            else:
                workload_started = time.monotonic()
                workload_elapsed = workload_started - started
                if (workload and status["healthy"] is True and not restarts_or_stalls and
                        workload_elapsed < args.duration):
                    kind, route, path = workload[workload_index % len(workload)]
                    workload_index += 1
                    fixture = None
                    if args.expect_equipment_sha256 and kind == "snapshot_request" and route == "equipment_configuration":
                        fixture = (equipment_revision, args.version, args.expect_equipment_sha256)
                    sensor_fixture = None
                    if kind == "history_request" and route == "sensor_series":
                        sensor_fixture = (status["cube_id"], status.get("boot_session_id"), *args.history_series)
                    outcome = probe_workload(get, base_url + path, equipment_fixture=fixture, sensor_fixture=sensor_fixture,
                                             measure_memory=kind == "snapshot_request" and route == "memory_blocks")
                    if fixture and "error" not in outcome:
                        equipment_digest_observed = True
                    read_ms = round((time.monotonic() - workload_started) * 1000)
                    failures += int("error" in outcome)
                    record(type=kind, elapsed_s=round(workload_elapsed, 2), route=route, read_ms=read_ms, **outcome)

            elapsed_now = time.monotonic() - started
            if elapsed >= args.duration:
                break
            next_tick = min(args.duration, (math.floor(elapsed_now / args.interval) + 1) * args.interval)
            time.sleep(max(0, started + next_tick - time.monotonic()))

        if args.expect_equipment_sha256 and not equipment_digest_observed and not failures:
            record(type="aborted", elapsed_s=round(time.monotonic() - started, 2), reason="equipment_digest_unobserved")
            return 2
        record(type="finished", elapsed_s=round(time.monotonic() - started, 2), samples=samples,
               failures=failures, uptime_discontinuities=restarts_or_stalls)
    return int(bool(failures or restarts_or_stalls))


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except KeyboardInterrupt:
        raise SystemExit(130) from None
