"""Compare two completed Founder captures of the same paused bench workload."""

import argparse
import json
import math
from pathlib import Path

from bench_identity import check_usage_totals
from firmware_image import valid_elf_fingerprint
from record_soak import (BOOT_SESSION_HEX, FOUNDER_ANALOG_OUTPUT_IDS, FOUNDER_AUX_OUTPUT_IDS, FOUNDER_OUTPUT_IDS,
                         INVENTORY_MINIMUMS, MEMORY_SAMPLE_MINIMUMS, OTA_SLOTS,
                         UINT32_MAX, bench_fixture_checks, summarize, workload_gap_checks)

DIGITAL_PORTS = FOUNDER_AUX_OUTPUT_IDS - FOUNDER_ANALOG_OUTPUT_IDS


def require_identity(report):
    for key in ("cube_id", "firmware"):
        value = report.get(key)
        if not isinstance(value, str) or not value.strip() or value.strip() != value:
            raise ValueError(f"Missing or invalid {key} in capture")
    boot, revision, slot = (report.get(key) for key in ("boot_session_id", "equipment_revision", "running_slot"))
    if not isinstance(boot, str) or not BOOT_SESSION_HEX.fullmatch(boot):
        raise ValueError("Both captures need a boot session")
    if type(revision) is not int or not 0 <= revision <= UINT32_MAX:
        raise ValueError("Both captures need an equipment revision")
    if not valid_elf_fingerprint(report.get("firmware_elf_sha256")):
        raise ValueError("Both captures need a nonzero ELF fingerprint")
    if slot is not None and slot not in OTA_SLOTS:
        raise ValueError("Invalid running slot in capture")


def output_counters(report):
    usage = report["output_command_usage"]
    return {**{port: usage.get(port) for port in sorted(FOUNDER_OUTPUT_IDS)},
            "timed_cutoffs": report["timed_digital_cutoff_counts"]}


def complete_counter(report, window):
    return bool(window and window["samples"] == report["samples"] and window["delta"] is not None)


def digital_totals(report, edge):
    usage = [report["output_command_usage"].get(port) for port in DIGITAL_PORTS]
    cutoffs = report["timed_digital_cutoff_counts"]
    if not all(complete_counter(report, window) for window in [cutoffs, *usage]):
        return None
    return cutoffs[edge]["deadline_count"], sum(window[edge]["starts"] for window in usage)


def idle_counters(report, required):
    """Zero duty at sample time cannot rule out a pulse between samples."""
    missing = []
    for name, window in output_counters(report).items():
        if window and (window["decreased"] or window["first"] != window["last"]):
            raise ValueError(f"Output counter changed during paused capture at {name}")
        if window and name in FOUNDER_OUTPUT_IDS:
            check_usage_totals(**window["last"])
        if not complete_counter(report, window):
            missing.append(name)
    if required and missing:
        raise ValueError("Incomplete idle counter evidence for " + ", ".join(missing))
    totals = digital_totals(report, "last")
    if totals and totals[0] > totals[1]:
        raise ValueError("Timed expirations exceed digital starts in a paused capture")
    return {"complete": not missing, "unverified": missing}


def check_shared_boot(before, after):
    for report in (before, after):
        for pool in ("heap", "psram"):
            low, current = f"{pool}_low_water_min_bytes", f"free_{pool}_min_bytes"
            # A partial low-water series may miss the smallest free reading.
            if (report["memory_metric_sample_counts"][low] == report["samples"]
                    and report[current] is not None and report[low] > report[current]):
                raise ValueError(f"Recorded low-water minimum exceeds {current}")
    if before["boot_session_id"] != after["boot_session_id"]:
        return "different_boots"
    # Legacy observations can omit the slot on both sides.
    if (before["firmware"] != after["firmware"] or
            before["firmware_elf_sha256"].lower() != after["firmware_elf_sha256"].lower() or
            before.get("running_slot") != after.get("running_slot")):
        raise ValueError("Contradictory firmware or slot observations in one boot")
    for early, late, order in ((before, after, "before_then_after"), (after, before, "after_then_before")):
        if early["controller_uptime"]["last_s"] >= late["controller_uptime"]["first_s"]:
            continue
        # Activity between separate windows is possible. A since-boot
        # counter cannot decrease between two ordered observations.
        following = output_counters(late)
        # A digital port was off at both boundaries. Its next interval
        # needs its own start, even if another port also ran in the gap.
        gap_s = late["controller_uptime"]["first_s"] - early["controller_uptime"]["last_s"]
        for name, first in output_counters(early).items():
            last = following[name]
            if first and last and any(last["first"][k] < value for k, value in first["last"].items()):
                raise ValueError(f"Output counter decreased within one boot at {name}")
            if (name in DIGITAL_PORTS and first and last
                    and first["delta"] is not None and last["delta"] is not None):
                added = last["first"]["on_ms"] - first["last"]["on_ms"]
                if added and last["first"]["starts"] == first["last"]["starts"]:
                    raise ValueError(f"Digital on-time increased without a new start at {name}")
                if (first["samples"] == early["samples"] and last["samples"] == late["samples"]
                        and added > (gap_s + 1) * 1000):
                    raise ValueError(f"Digital on-time exceeds the uptime gap at {name}")
        # Both boundaries are paused and off. A new expiry needs a new start.
        previous, current = digital_totals(early, "last"), digital_totals(late, "first")
        if previous and current and current[0] - previous[0] > current[1] - previous[1]:
            raise ValueError("Timed expirations exceed digital starts between paused captures")
        for pool in ("heap", "loop_stack", "psram"):
            field = f"{pool}_low_water_min_bytes"
            if early[field] is not None and late[field] is not None and late[field] > early[field]:
                raise ValueError(f"Recorded {pool} low-water minimum increased within one boot")
        return order
    # Distinct first and last seconds inside the intersection prove
    # overlap. A shared boundary second alone cannot establish it.
    left, right = before["controller_uptime"], after["controller_uptime"]
    if max(left["first_s"], right["first_s"]) < min(left["last_s"], right["last_s"]):
        following = output_counters(after)
        for name, first in output_counters(before).items():
            last = following[name]
            if (complete_counter(before, first) and complete_counter(after, last)
                    and first["first"] != last["first"]):
                raise ValueError(f"Counter mismatch in overlapping paused captures at {name}")
    return "overlap_or_shared_second"


def require_recorded_fixture(report):
    require_identity(report)
    for field, check in report["controller_identity_checks"].items():
        if not check["passed"]:
            raise ValueError(f"Capture does not match the recorded identity for {field}")
    if not all(check["passed"] for check in report["required_sensor_source_checks"].values()):
        raise ValueError("Missing recorded sensor source during capture")
    checks = bench_fixture_checks(report)
    if not checks.get("inventory_floors_passed", True):
        raise ValueError("Capture falls below recorded inventory minimum")
    if not checks.get("analog_setpoint_check", {}).get("passed", True):
        raise ValueError("Capture lacks recorded zero analog setpoints")


def require_comparable_run(report):
    require_recorded_fixture(report)
    check_status_encoding(report)
    if not all(check["passed"] for check in workload_gap_checks(report).values()):
        raise ValueError("Capture exceeded a recorded workload route gap")
    samples = report["samples"]
    uptime = report["controller_uptime"]
    if report["changed_fixture_fields"]:
        raise ValueError("Fixture changed during recording: " + ", ".join(report["changed_fixture_fields"]))
    if not (report["status_checks_passed"] and report["workload_checks_passed"] and samples > 1):
        raise ValueError("Both captures must be healthy, completed and cover all selected routes")
    if report["paused_output_samples"] != samples:
        raise ValueError("Both captures need recorded Pause and zero duty for every output")
    advance = uptime["advance_s"]
    if uptime["samples_with_evidence"] != samples or advance is None or advance <= 0:
        raise ValueError("Both captures need continuous uptime evidence from one boot")
    if any(report["inventory_sample_counts"].get(field) != samples for field in INVENTORY_MINIMUMS):
        raise ValueError("Both captures need inventory evidence in every sample")
    if not report["valid_sensor_inventory"]["stable"]:
        raise ValueError("Both captures need the same valid sensor sources throughout their own samples")


def equipment_digests(report):
    pin = report.get("expected_equipment_sha256")
    evidence = report["equipment_digest_evidence"]
    observed = evidence["first"]
    # Keep observed configuration identity separate from a predeclared pin.
    if pin is not None or evidence["observed"]:
        if (not evidence["stable"] or not valid_elf_fingerprint(observed) or
                (pin is not None and pin != observed)):
            raise ValueError("Both captures need the same verified equipment digest")
    return {"observed_equipment_sha256": observed, "verified_equipment_sha256": pin}


def check_status_encoding(report):
    mode = report["requested_status_encoding"]
    # Older files have no declared mode. Each run must support its own
    # declaration even if the two runs deliberately use different modes.
    if mode is None:
        return
    if mode == "alternating":
        evidence = report["alternating_status"]
        if not evidence or not evidence["order_and_measurements_complete"]:
            raise ValueError("Incomplete alternating status encoding evidence")
        plain = evidence["modes"]["identity"]
        if plain["wire_bytes"] != plain["decoded_bytes"]:
            raise ValueError("Inconsistent identity bytes in alternating status encoding")
        return
    transfer = report["status_transfer"]
    if (mode not in ("identity", "deflate") or transfer["samples_by_encoding"] != {mode: report["samples"]} or
            (mode == "identity" and transfer["wire_bytes"] != transfer["decoded_bytes"])):
        raise ValueError("Missing or inconsistent status encoding evidence in workload")


def comparison(before, after):
    return {"before": before, "after": after,
            "delta": after - before if before is not None and after is not None else None}


def sampled_comparison(previous, current, before_count, after_count, before_total, after_total):
    metric = comparison(previous, current)
    metric.update(before_samples=before_count, after_samples=after_count)
    if before_count != before_total or after_count != after_total:
        metric["delta"] = None
    return metric


def client_http_comparison(previous, current, before, after, route, count_field):
    first = before["http_client_read_coverage"].get(route, {})
    last = after["http_client_read_coverage"].get(route, {})
    return sampled_comparison(previous, current, first.get(count_field, 0), last.get(count_field, 0),
                              first.get("reads", 0), last.get("reads", 0))


def compare_reports(before, after, mqtt_state=None, *, require_idle_counters=False):
    idle = {}
    for name, report in (("before", before), ("after", after)):
        require_comparable_run(report)
        idle[name] = idle_counters(report, require_idle_counters)
        if mqtt_state and report[f"mqtt_{mqtt_state}_samples"] != report["samples"]:
            raise ValueError(f"Both captures need MQTT {mqtt_state} in every recorded sample")
    fixture_fields = ("cube_id", "equipment_revision", "interval_s", *INVENTORY_MINIMUMS.values())
    differences = [field for field in fixture_fields if before[field] != after[field]]
    digests = equipment_digests(before)
    if digests != equipment_digests(after):
        raise ValueError("Both captures need the same verified equipment digest")
    sensors = before["valid_sensor_inventory"]["first_sources"]
    if sensors != after["valid_sensor_inventory"]["first_sources"]:
        differences.append("valid_sensor_sources")
    if differences:
        raise ValueError(f"Capture fixture differs in {', '.join(differences)}")
    relation = check_shared_boot(before, after)

    workloads = {}
    for kind in ("history", "snapshot"):
        previous, current = (report[f"{kind}_workload"] for report in (before, after))
        if (previous["routes"] != current["routes"] or previous.get("series") != current.get("series")):
            raise ValueError(f"Capture {kind} workload differs")
        for route in previous["routes"]:
            workloads[f"{kind}/{route}"] = {
                field: client_http_comparison(previous[field].get(route), current[field].get(route),
                                              before, after, f"{kind}/{route}", count_field)
                for field, count_field in (("read_peaks_ms", "timed_reads"), ("response_peaks_bytes", "sized_reads"))
            }

    run_fields = ("firmware", "firmware_elf_sha256", "running_slot", "boot_session_id", "samples",
                  "recorded_duration_s", "controller_uptime", "history_capture_counts",
                  "mqtt_connected_samples", "mqtt_disconnected_samples", "requested_status_encoding", "status_transfer", "status_encoder")
    metrics = {field: comparison(before[field], after[field]) for field in ("max_sample_gap_s", "max_wall_clock_gap_s")}
    capture_peak = comparison(before["history_capture_window_peak_us"], after["history_capture_window_peak_us"])
    for side, report in (("before", before), ("after", after)):
        counts = report["history_capture_counts"] or {}
        capture_peak[f"{side}_captures"] = (counts.get("delta") or {}).get("capture_count")
    metrics["history_capture_window_peak_us"] = capture_peak
    for field, count_field in (("status_read_peak_ms", "timed_reads"), ("status_response_peak_bytes", "sized_reads")):
        metrics[field] = client_http_comparison(before[field], after[field], before, after, "status", count_field)
    for field in MEMORY_SAMPLE_MINIMUMS.values():
        metrics[field] = sampled_comparison(before[field], after[field], before["memory_metric_sample_counts"][field],
                                            after["memory_metric_sample_counts"][field], before["samples"], after["samples"])
    return {
        "uptime_relation": relation,
        "fixture": {**{key: before[key] for key in fixture_fields}, "valid_sensor_sources": sensors, **digests},
        "runs": {name: {**{key: report[key] for key in run_fields},
                        "idle_counters": idle[name]}
                 for name, report in (("before", before), ("after", after))},
        "metrics": metrics,
        "workloads": workloads,
    }


def compare_status_windows(before, after, seconds, mqtt_state=None, *, max_route_gap_s=None, same_image_workload=False,
                           require_idle_counters=False):
    if max_route_gap_s is not None and (type(max_route_gap_s) not in (int, float) or not 0 < max_route_gap_s < math.inf):
        raise ValueError("The workload route gap limit must be positive and finite")
    runs = {}
    reports = {}
    fixture = None
    for label, path in (("before", before), ("after", after)):
        report = summarize(path, window_s=seconds)
        require_recorded_fixture(report)
        samples = report["samples"]
        uptime = report["controller_uptime"]
        sensors = report["valid_sensor_inventory"]
        if (samples < 2 or report["changed_fixture_fields"] or report["unhealthy_samples"] or
                report["paused_output_samples"] != samples or uptime["samples_with_evidence"] != samples or
                not uptime["advance_s"] or not sensors["stable"] or report["uptime_discontinuities"]):
            raise ValueError(f"Insufficient stable, healthy paused fixture evidence in {label} window")
        if mqtt_state and report[f"mqtt_{mqtt_state}_samples"] != samples:
            raise ValueError(f"Missing MQTT {mqtt_state} evidence in {label} window")
        if any(report["inventory_sample_counts"].get(field) != samples for field in INVENTORY_MINIMUMS):
            raise ValueError(f"Missing inventory evidence in {label} window")
        if report["alternating_status"] and not report["alternating_status"]["order_and_measurements_complete"]:
            raise ValueError(f"Incomplete alternating transport evidence in {label} window")
        current = {key: report[key] for key in ("cube_id", "equipment_revision", "interval_s", *INVENTORY_MINIMUMS.values())}
        current.update(equipment_digests(report))
        current["valid_sensor_sources"] = sensors["first_sources"]
        if same_image_workload:
            check_status_encoding(report)
            if (not current["verified_equipment_sha256"] or not report.get("expected_elf_sha256")
                    or report["expected_elf_sha256"].lower() != report["firmware_elf_sha256"].lower()):
                raise ValueError("Recorder comparison requires verified equipment and pinned ELF digests")
            current.update({key: report[key] for key in (
                "firmware", "planned_route_gap_s", "requested_status_encoding",
                "require_zero_analog_setpoints", "min_valid_sensors", "min_configured_equipment", "min_automatic_rules")})
            current.update(firmware_elf_sha256=report["firmware_elf_sha256"].lower(),
                           identity_guards=sorted(report["controller_identity_checks"]),
                           history_routes=report["history_workload"]["routes"],
                           history_series=report["history_workload"]["series"],
                           snapshot_routes=report["snapshot_workload"]["routes"],
                           required_sensor_sources=sorted(report["expected_valid_sensor_sources"]))
        if fixture is not None and current != fixture:
            differences = [key for key in current if fixture.get(key) != current[key]]
            raise ValueError("Window fixtures differ (board, revision, interval, inventory, equipment digest or workload): "
                             + ", ".join(differences))
        fixture = current
        reports[label] = report
        runs[label] = {key: report[key] for key in (
            "firmware", "firmware_elf_sha256", "running_slot", "boot_session_id", "controller_uptime", "samples", "errors",
            "max_sample_gap_s", "max_wall_clock_gap_s", "max_workload_route_gaps_s", "workload_route_gap_windows_s", "status_response_peak_bytes", "http_body_length_failures",
            "requested_status_encoding", "status_transfer", "alternating_status", "status_poll_slots", "status_short_read_windows",
            "status_short_body_byte_comparison")}
        runs[label]["idle_counters"] = idle_counters(report, require_idle_counters)
        runs[label]["memory_minimums"] = {
            field: {"minimum_bytes": report[field], "samples": count}
            for field, count in report["memory_metric_sample_counts"].items()
        }
        if report["planned_route_gap_s"] is not None:
            runs[label]["planned_route_gap_checks"] = workload_gap_checks(report)
        if max_route_gap_s is not None:
            runs[label]["workload_route_gap_checks"] = workload_gap_checks(report, max_route_gap_s)
        runs[label]["history_routes"] = report["history_workload"]["routes"]
        runs[label]["history_series"] = report["history_workload"]["series"]
        runs[label]["snapshot_routes"] = report["snapshot_workload"]["routes"]
    relation = check_shared_boot(reports["before"], reports["after"])
    return {"elapsed_start_s": 0, "elapsed_end_exclusive_s": seconds, "uptime_relation": relation,
            "fixture": fixture, "runs": runs}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("before", type=Path, help="Starting recorder JSONL log")
    parser.add_argument("after", type=Path, help="Follow-up recorder JSONL log")
    parser.add_argument("--mqtt-state", choices=("connected", "disconnected"),
                        help="Require the selected MQTT state in every sample of both captures")
    parser.add_argument("--require-idle-counters", action="store_true",
                        help="Require complete unchanged output usage and timer counts in both paused runs")
    parser.add_argument("--status-window-s", type=int, metavar="SECONDS",
                        help="Describe status results in equal initial elapsed windows, including failed reads")
    parser.add_argument("--max-workload-route-gap-s", type=float, metavar="SECONDS",
                        help="Report per-route gaps against this limit in both status windows (retains stricter recorded limits)")
    parser.add_argument("--same-image-workload", action="store_true",
                        help="Require matching pinned image, equipment, route order, series, encoding and capture guards")
    args = parser.parse_args()
    if args.same_image_workload and args.status_window_s is None:
        parser.error("--same-image-workload requires --status-window-s")
    if args.max_workload_route_gap_s is not None and args.status_window_s is None:
        parser.error("--max-workload-route-gap-s requires --status-window-s")
    try:
        if args.status_window_s is None:
            report = compare_reports(summarize(args.before), summarize(args.after), args.mqtt_state,
                                     require_idle_counters=args.require_idle_counters)
        else:
            report = compare_status_windows(args.before, args.after, args.status_window_s, args.mqtt_state,
                                            max_route_gap_s=args.max_workload_route_gap_s, same_image_workload=args.same_image_workload,
                                            require_idle_counters=args.require_idle_counters)
    except (OSError, ValueError, TypeError, KeyError) as error:
        parser.error(str(error))
    print(json.dumps(report, indent=2, allow_nan=False))


if __name__ == "__main__":
    main()
