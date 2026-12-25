"""Record a paused GROVA bench controller without changing its configuration."""

import argparse
import hashlib
import json
import math
import re
import time
import zlib
from contextlib import contextmanager
from datetime import datetime, timezone
from http.client import HTTPException, IncompleteRead, RemoteDisconnected
from pathlib import Path
from urllib.error import HTTPError, URLError
from urllib.parse import urlencode, urlsplit
from urllib.request import HTTPRedirectHandler, Request, build_opener

# Keep the recorder's public imports available to existing bench tools.
from soak_schema import (
    BOOT_SESSION_HEX, EQUIPMENT_EXPORT_MAX, FOUNDER_ANALOG_OUTPUT_IDS, FOUNDER_AUX_OUTPUT_IDS,
    FOUNDER_EQUIPMENT_IDS, FOUNDER_EQUIPMENT_SLOTS, FOUNDER_OUTPUT_IDS, FOUNDER_PROFILE,
    FOUNDER_PWM_PORTS, FOUNDER_RULES_PER_SLOT, HISTORY_PATHS, HISTORY_ROUTES, INVENTORY_MINIMUMS,
    INVENTORY_OPTIONS, MEMORY_CHANGE_FIELDS, MEMORY_FLOORS, MEMORY_SAMPLE_MINIMUMS, OTA_SLOTS,
    PREVIEW_ROUTES, SAMPLE_MINIMUMS, SHA256_HEX, SNAPSHOT_PATHS, SNAPSHOT_ROUTES, STATUS_MAX_BODY, STATUS_PATH,
    UINT32_MAX, IdentityContinuity, all_output_duties_zero, command_usage, equipment_inventory,
    exact_zero_readings, output_ports, parse_controller_json, parse_timestamp,
    replay_identity_requirements, reported_analog_setpoints, reported_output_duties, reported_output_usage,
    reports_all_outputs_off, same_controller_boot, uint32_fields, unique_bench_fields,
    valid_boot_session, valid_label, valid_elf_fingerprint, valid_uint32, wall_elapsed,
)

from soak_metrics import (
    CONTROL_COUNT_FIELDS, CUTOFF_TIMING_FIELDS, DASHBOARD_COUNTS, DASHBOARD_FIELDS, ENCODING_OUTCOMES,
    HISTORY_ALLOCATIONS, HISTORY_OMISSION_FIELDS, HTTP_CLIENT_PEAK_FIELDS, HTTP_COUNT_FIELDS,
    HTTP_INPUT_COUNTS, HTTP_INPUT_FIELDS, HTTP_INPUT_PEAKS, HTTP_PEAK_METRICS, HTTP_PREVIEW_ROUTES,
    HTTP_REPORT_ROUTES, HTTP_TIMING_FIELDS, HTTP_WORKLOAD_ROUTES, I2C_MUX_STATES, I2C_SCAN_COUNTERS,
    LOOP_STAGES, MEMORY_REGIONS, MQTT_COMPACT_STATUS_COUNT, MQTT_LOOKUP_FIELDS, MQTT_PUBLISH_METRICS,
    MQTT_RECEIVE_FRAME_COUNT_FIELDS, MQTT_SERVICE_COUNT_FIELDS, MQTT_TCP_FIELDS, MQTT_TCP_FLAGS,
    MQTT_TELEMETRY_COUNT_FIELDS, MQTT_TELEMETRY_REQUIRED_FIELDS, MQTT_TLS_FIELDS, MQTT_TRANSPORT_COUNT_FIELDS,
    MQTT_VIRTUAL_TELEMETRY_COUNT_FIELDS, ROUTE_SEND_FIELDS, STATUS_SEND_FAILURE_FIELD, TIMING_PEAK_FIELDS,
    TRANSPORT_ERRORS, CountWindow, GapWindow, HttpWindow, PairedStatusTiming, compare_last_write,
    compare_short_body, control_http_timing, cutoff_timing, dashboard_timing, history_capture_timing,
    history_storage, http_input_timing, http_timing, i2c_root_scan, memory_regions, mqtt_telemetry_counts,
    mqtt_telemetry_timing, mqtt_virtual_telemetry, route_timings, sensor_stop_evidence, status_failure_delta,
    status_write_failure, untouched_http_routes, update_timing_peaks, wifi_rssi, workload_send_counts,
)
from soak_report import (
    bench_fixture_checks, check_http_peaks, check_http_unavailable, check_inventory_floors,
    check_memory_floors, check_workload_gaps, elapsed_prefix, sensor_abort_report, summarize, summarize_rows,
    workload_gap_checks,
)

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


WORKLOAD_MIN_INTERVAL_S = 5
SUMMARY_WINDOW_MINUTES = 15
WORKLOAD_MAX_BODY = 1024 * 1024
HTTP_BODY_DEADLINE_S = 10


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


def encoding_evidence(headers):
    outcome = headers.get("X-GROVA-Status-Encoding")
    duration = headers.get("X-GROVA-Encode-Us", "")
    if outcome in ENCODING_OUTCOMES and re.fullmatch(r"[0-9]{1,10}", duration) and int(duration) <= UINT32_MAX:
        return {"encode_outcome": outcome, "encode_us": int(duration)}
    return {}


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


def sensor_series_evidence(raw, fixture):
    cube, boot, source, signal = fixture
    data = parse_controller_json(raw.decode("utf-8"))
    if (not valid_label(cube) or not valid_boot_session(boot) or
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


@contextmanager
def recording_output(path, started):
    with path.open("x", encoding="utf-8", buffering=1) as output:
        last_type = None

        def record(**fields):
            nonlocal last_type
            row = {"at": datetime.now(timezone.utc).isoformat(), **fields}
            output.write(json.dumps(row, allow_nan=False) + "\n")
            last_type = fields["type"]

        try:
            yield record
        except KeyboardInterrupt:
            if last_type not in (None, "finished", "aborted"):
                record(type="aborted", elapsed_s=round(time.monotonic() - started, 2), reason="operator_interrupt")
            raise


def _argument_parser():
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
    return parser


def main():
    parser = _argument_parser()
    args = parser.parse_args()
    if args.cube_id is not None and not valid_label(args.cube_id):
        parser.error("--cube-id requires a non-empty controller ID")
    if args.expect_elf_sha256 is not None:
        if not valid_elf_fingerprint(args.expect_elf_sha256):
            parser.error("--expect-elf-sha256 must be a nonzero fingerprint of 64 hexadecimal digits")
        args.expect_elf_sha256 = args.expect_elf_sha256.lower()
    if args.expect_boot_session is not None:
        args.expect_boot_session = args.expect_boot_session.lower()
        if not valid_boot_session(args.expect_boot_session):
            parser.error("--expect-boot-session must be 16 hexadecimal digits")
    if args.expect_equipment_revision is not None and not valid_uint32(args.expect_equipment_revision):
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
                          valid_boot_session(report["boot_session_id"]) and
                          valid_elf_fingerprint(report["firmware_elf_sha256"]) and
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
    return _record_live(parser, args, required_sources)


def _record_live(parser, args, required_sources):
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
                if not valid_label(identity):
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
                if not valid_uint32(equipment_revision):
                    record(type="aborted", elapsed_s=round(elapsed, 2), reason="equipment_revision_unavailable")
                    return 2
                elf_sha256 = status.get("firmware_elf_sha256")
                if "firmware_elf_sha256" in status:
                    if not valid_elf_fingerprint(elf_sha256):
                        record(type="aborted", elapsed_s=round(elapsed, 2), reason="invalid_firmware_build")
                        return 2
                    elf_sha256 = elf_sha256.lower()
                ota = status.get("firmware_ota")
                running_slot = ota.get("running_slot") if isinstance(ota, dict) else None
                if running_slot is not None and running_slot not in OTA_SLOTS:
                    record(type="aborted", elapsed_s=round(elapsed, 2), reason="invalid_ota_slot")
                    return 2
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
                if "boot_session_id" in status and not valid_boot_session(boot_session_id):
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
