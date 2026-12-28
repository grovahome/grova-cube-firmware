"""Field validators and observation windows shared by capture and offline reports."""

import math
import socket
from http.client import RemoteDisconnected

from soak_schema import (
    HISTORY_ROUTES, PREVIEW_ROUTES, SNAPSHOT_ROUTES, UINT32_MAX, same_controller_boot, uint32_fields,
    valid_boot_session,
)


LOOP_STAGES = ("wifi_ota", "sensors", "clock", "display_input", "web", "serial", "mqtt", "control")
HTTP_WORKLOAD_ROUTES = ("status", *(f"history/{route}" for route in HISTORY_ROUTES),
                        *(f"snapshot/{route}" for route in SNAPSHOT_ROUTES))
HTTP_PREVIEW_ROUTES = tuple(f"preview/{route}" for route in PREVIEW_ROUTES)
HTTP_REPORT_ROUTES = (*HTTP_WORKLOAD_ROUTES, *HTTP_PREVIEW_ROUTES)
HTTP_CLIENT_PEAK_FIELDS = {
    "read_ms": ("timed_reads", "status_read_peak_ms", "read_peaks_ms"),
    "read_bytes": ("sized_reads", "status_response_peak_bytes", "response_peaks_bytes"),
}
_HTTP_METRICS = ("build_us", "send_us", "bytes")
HTTP_PEAK_METRICS = (*_HTTP_METRICS, *HTTP_CLIENT_PEAK_FIELDS)
TIMING_PEAK_FIELDS = tuple(f"max_{metric}" for metric in _HTTP_METRICS)
HTTP_TIMING_FIELDS = tuple(f"last_{metric}" for metric in _HTTP_METRICS) + TIMING_PEAK_FIELDS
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


MQTT_SERVICE_COUNT_FIELDS = ("receive_budget_disconnects",)
MQTT_RECEIVE_FRAME_COUNT_FIELDS = ("receive_frame_disconnects",)
MQTT_TRANSPORT_COUNT_FIELDS = ("transport_write_failures",)
CUTOFF_TIMING_FIELDS = ("deadline_count", "last_lag_us", "max_lag_us")
I2C_SCAN_COUNTERS = ("completed_count", "scope_failure_count", "transport_failure_count")
I2C_MUX_STATES = ("unknown", "absent", "isolation_required", "available")


ENCODING_OUTCOMES = ("compressed", "input_limit", "workspace_unavailable", "buffer_unavailable",
                     "codec_error", "deadline", "wire_limit")


TRANSPORT_ERRORS = {
    TimeoutError: "timeout",
    ConnectionRefusedError: "connection_refused",
    RemoteDisconnected: "remote_disconnected",
    ConnectionResetError: "connection_reset",
    ConnectionAbortedError: "connection_aborted",
    BrokenPipeError: "broken_pipe",
    socket.gaierror: "name_resolution",
}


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
    if type(status) is not int or not 100 <= status <= 599 or len(counters) != len(HTTP_TIMING_FIELDS):
        return None
    # The firmware includes the latest response in each since-boot maximum.
    if any(counters[f"last_{metric}"] > counters[f"max_{metric}"] for metric in _HTTP_METRICS):
        return None
    counts = uint32_fields(row, count_fields)
    if (len(counts) == len(count_fields) and
            all(count <= counts["response_count"] for count in counts.values())):
        counters.update(counts)
    return {"last_status": status, **counters}


def _route_timing(row, count_fields):
    timing = http_timing(row, count_fields)
    if timing is not None and "response_count" in timing:
        failures = uint32_fields(row, ("send_failure_count",)).get("send_failure_count")
        if failures is not None and failures <= timing["response_count"]:
            timing["send_failure_count"] = failures
    return timing


def control_http_timing(row):
    return _route_timing(row, CONTROL_COUNT_FIELDS)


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
        timing = _route_timing(value.get(route), HTTP_COUNT_FIELDS)
        if timing is not None:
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
                    0 <= elapsed < math.inf and valid_boot_session(boot))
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


class AlternatingStatus:
    """Accumulate alternating identity and deflate requests, including failed attempts."""

    def __init__(self, interval):
        self.pairs = PairedStatusTiming(interval)
        self.complete = True
        self.attempts = 0
        self.modes = {
            name: {"attempts": 0, "samples": 0, "failures": 0, "short_bodies": 0,
                   "wire_bytes": 0, "decoded_bytes": 0, "read_ms_sum": 0, "read_ms_max": None}
            for name in ("identity", "deflate")
        }

    def record(self, kind, row, read_ms):
        mode = row.get("content_encoding" if kind == "sample" else "requested_encoding")
        expected = ("identity", "deflate")[self.attempts % 2]
        self.pairs.record(expected, row)
        self.attempts += 1
        if mode != expected or read_ms is None:
            self.complete = False
        if mode not in ("identity", "deflate"):
            return
        side = self.modes[mode]
        side["attempts"] += 1
        if read_ms is not None:
            side["read_ms_sum"] += read_ms
            side["read_ms_max"] = max(side["read_ms_max"] or 0, read_ms)
        if kind == "error":
            side["failures"] += 1
            side["short_bodies"] += row.get("reason") == "body_length"
            return
        side["samples"] += 1
        for target, field in (("wire_bytes", "bytes"), ("decoded_bytes", "decoded_bytes")):
            value = row.get(field)
            if type(value) is int and value > 0:
                side[target] += value
            else:
                self.complete = False

    def result(self):
        return {"order_and_measurements_complete": self.complete, "modes": self.modes,
                "paired_read_timing": self.pairs.result(self.attempts)}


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


class ControllerHttp:
    """Collect per-boot HTTP counters independently of the recorder's own reads."""

    _routes = {"history": HISTORY_ROUTES, "preview": PREVIEW_ROUTES, "snapshot": SNAPSHOT_ROUTES}

    def __init__(self):
        self.status_peaks = {}
        self.control_peaks = {}
        self.status_counts = CountWindow()
        self.status_failures = CountWindow((STATUS_SEND_FAILURE_FIELD,))
        self.dashboard = HttpWindow(DASHBOARD_COUNTS, ("active", "max_elapsed_ms", "max_step_us"))
        self.http_input = HttpWindow(HTTP_INPUT_COUNTS, HTTP_INPUT_PEAKS)
        self.same_boot = True
        self.control_counts = CountWindow(CONTROL_COUNT_FIELDS)
        self.control_sends = CountWindow(ROUTE_SEND_FIELDS)
        self.route_peaks = {group: {} for group in self._routes}
        self.route_counts = {group: {} for group in self._routes}
        self.route_sends = {}

    def _record_route(self, group, route, timing):
        if "response_count" in timing:
            windows = self.route_counts[group]
            if route not in windows:
                windows[route] = CountWindow()
            windows[route].record(timing)
        if "send_failure_count" in timing:
            key = f"{group}/{route}"
            if key not in self.route_sends:
                self.route_sends[key] = CountWindow(ROUTE_SEND_FIELDS)
            self.route_sends[key].record(timing)

    def record(self, first, row):
        self.same_boot &= same_controller_boot(first, row)
        self.dashboard.record(dashboard_timing(row.get("dashboard_http_timing")))
        self.http_input.record(http_input_timing(row.get("http_input")))
        untouched = row.get("untouched_http_routes")
        if not isinstance(untouched, dict):
            untouched = {}
        status = http_timing(row.get("status_http_timing"))
        if status is not None:
            update_timing_peaks(self.status_peaks, status)
            self.status_counts.record(status)
        elif row.get("status_http_timing") is None and untouched.get("status") is True:
            self.status_counts.record(dict.fromkeys(HTTP_COUNT_FIELDS, 0))
        self.status_failures.record(uint32_fields(row, (STATUS_SEND_FAILURE_FIELD,)))
        control = control_http_timing(row.get("control_http_timing"))
        if control is not None:
            update_timing_peaks(self.control_peaks, control)
            self.control_counts.record(control)
            self.control_sends.record(control)
        for group, routes in self._routes.items():
            raw = row.get(f"{group}_http_timing", {})
            # Only explicit, untouched routes get a zero baseline. They have
            # no response measurements until the first actual request.
            zero_routes = untouched.get(group)
            if isinstance(zero_routes, list) and isinstance(raw, dict):
                for route in routes:
                    if route in zero_routes and route not in raw:
                        self._record_route(group, route, dict.fromkeys(HTTP_COUNT_FIELDS + ROUTE_SEND_FIELDS, 0))
            for route, timing in route_timings(raw, routes).items():
                update_timing_peaks(self.route_peaks[group].setdefault(route, {}), timing)
                self._record_route(group, route, timing)

    def route_failures(self):
        return {key: window.summarize() for key, window in self.route_sends.items()}

    def summarize(self):
        return {
            "status_http_peaks_since_boot": self.status_peaks,
            "control_http_peaks_since_boot": self.control_peaks,
            **{f"{group}_http_peaks_since_boot": peaks for group, peaks in self.route_peaks.items()},
            "status_http_counts": self.status_counts.summarize(),
            "status_http_send_failure_counts": self.status_failures.summarize(),
            "dashboard_http_window": self.dashboard.summarize(self.same_boot),
            "http_input_window": self.http_input.summarize(self.same_boot),
            "control_http_counts": self.control_counts.summarize(),
            "control_http_send_counts": self.control_sends.summarize(),
            **{f"{group}_http_counts": {route: window.summarize() for route, window in windows.items()}
               for group, windows in self.route_counts.items()},
        }
