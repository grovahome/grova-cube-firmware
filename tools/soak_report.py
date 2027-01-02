"""Summarize a stream of Founder observations and check bench report limits offline."""

import math
from collections import Counter, deque
from statistics import median

from soak_metrics import (
    ENCODING_OUTCOMES, HISTORY_ALLOCATIONS, HISTORY_OMISSION_FIELDS, HTTP_CLIENT_PEAK_FIELDS,
    I2C_SCAN_COUNTERS, LOOP_STAGES, MQTT_COMPACT_STATUS_COUNT, MQTT_LOOKUP_FIELDS, MQTT_PUBLISH_METRICS,
    MQTT_RECEIVE_FRAME_COUNT_FIELDS, MQTT_SERVICE_COUNT_FIELDS, MQTT_TCP_FIELDS, MQTT_TCP_FLAGS,
    MQTT_TELEMETRY_COUNT_FIELDS, MQTT_TLS_FIELDS, MQTT_TRANSPORT_COUNT_FIELDS,
    MQTT_VIRTUAL_TELEMETRY_COUNT_FIELDS, TRANSPORT_ERRORS, ControllerHttp, CountWindow, GapWindow,
    AlternatingStatus, compare_last_write, compare_short_body, cutoff_timing, history_capture_timing,
    history_storage, i2c_root_scan, memory_regions, mqtt_telemetry_counts, mqtt_telemetry_timing,
    status_failure_delta, status_write_failure, update_timing_peaks, wifi_rssi, workload_send_counts,
)
from soak_schema import (
    FOUNDER_ANALOG_OUTPUT_IDS, FOUNDER_OUTPUT_IDS, HISTORY_ROUTES, INVENTORY_MINIMUMS, INVENTORY_OPTIONS,
    MEMORY_CHANGE_FIELDS, MEMORY_FLOORS, MEMORY_SAMPLE_MINIMUMS, SAMPLE_MINIMUMS, SHA256_HEX, SNAPSHOT_ROUTES,
    UINT32_MAX, IdentityContinuity, all_output_duties_zero, command_usage, exact_zero_readings,
    parse_controller_json, parse_timestamp, replay_identity_requirements, same_controller_boot, uint32_fields,
    valid_boot_session, valid_sensor_series_evidence, wall_elapsed,
)


def workload_success(kind, row):
    """A response only counts if the recorded evidence could come from the live reader."""
    size = row.get("bytes")
    if "error" in row or row.get("status") != 200 or type(size) is not int or size <= 0:
        return False
    if kind == "history_request" and row.get("route") == "sensor_series":
        return valid_sensor_series_evidence(row.get("sensor_series"))
    return True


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
                    record = parse_controller_json(line)
                    if not isinstance(record, dict):
                        raise ValueError("Expected a record object")
                    if not isinstance(record.get("type"), str):
                        raise ValueError("Expected a record type")
                except ValueError as error:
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
    transport = AlternatingStatus(interval) if start.get("status_encoding") == "alternating" else None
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
    controller_http = ControllerHttp()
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
        if transport and kind in ("sample", "error"):
            transport.record(kind, row, read_ms if has_read_time else None)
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
            successful = workload_success(kind, row)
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
        if type(uptime) is int and uptime >= 0 and valid_boot_session(boot):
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
        controller_http.record(first_sample, row)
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
    healthy_samples = counts["sample"] > 0 and not (errors or unhealthy_samples or discontinuities or continuity.failure_reason)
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
        "alternating_status": transport.result() if transport else None,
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
        "route_http_send_failure_counts": controller_http.route_failures(),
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
        **controller_http.summarize(),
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


def mqtt_report_checks(report, args, mqtt_limits, publish_limits):
    """Evaluate requested limits against a completed or interim report."""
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
    return mqtt_checks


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
