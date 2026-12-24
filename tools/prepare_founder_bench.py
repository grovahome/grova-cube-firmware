"""Prepare and preflight a local Founder development bench plan. Never create observations."""

import argparse
from contextlib import ExitStack
import json
from pathlib import Path

import check_founder_bench as bench
from analyze_off_trace import measurement
from check_rtc_retention import MAX_INTERVAL_MS, integer
from check_sensor_recovery import ADDRESSES, PHYSICAL_SIGNALS, SOURCE
from firmware_image import read_ota_image, validate_chip_revision, verify_ota_image_data
from record_soak import FOUNDER_OUTPUT_IDS, OTA_SLOTS, UINT32_MAX
from select_ota_release import release_version


INSTRUCTIONS = """# Arbeitsblätter für die Founder-Werkbank

1. Aufbau und Vorgaben vor dem Versuch in ../plan.json eintragen.
   null bezeichnet ein leeres Feld. Keine Werte aus Beispielen übernehmen.
   Zeiten für RTC und Sensoren als ganze Millisekunden eintragen.
   Spannungen, Messfenster, CSV-Zeiten und Lüfterpegel als Dezimalzeichenfolgen angeben.
   Die Spannungsgrenzen enthalten Minimum und Maximum, Messungen Wert und absoluten Fehler.
   Für jeden Ausgang stehen die drei Felder für AUS, EIN und absoluten Fehler.
2. Mit prepare_founder_bench.py preflight die Vorgaben prüfen und den
   plan_sha256 des vereinbarten Plans separat sichern.
3. Nur bei einem echten Versuch das passende Arbeitsblatt als
   ../<Versuch>/record.json kopieren. plan_sha256, Messgerät, Datum
   (JJJJ-MM-TT) und tatsächliche Beobachtungen eintragen. Für Reset die
   vier Felder aus dem Abschnitt reset des Plans unverändert übernehmen.
   Bei SHT4x und SCD41 beide Deskriptoren samt Prüfsummen erfassen.
4. Originaldateien nach docs/founder-bench-qualification.md ablegen.
   Mit check_founder_bench.py auswerten. Die Hardwareabnahme bleibt offen.
"""


def stage_plan(name):
    if name in ("power", "manual"):
        pins = bench.RAILS if name == "power" else bench.STRAPS
        return {"limits_v": {pin: [None, None] for pin in sorted(pins)}}
    if name in ("reset", "ota"):
        plan = dict.fromkeys(bench.TRACE_FIELDS)
        plan["channels"] = {pin: [None]*3 for pin in sorted(FOUNDER_OUTPUT_IDS)}
        if name == "ota":
            plan["slot"] = None
        return plan
    if name == "rtc":
        return dict(min_duration_ms=None, max_error_ms=None)
    if name in ("sensor", "bus"):
        return dict(source=None, signal=None, max_loss_to_sample_ms=None, max_reconnect_to_sample_ms=None)
    if name in ("FAN1", "FAN2"):
        return dict(levels_pct=[None]*3, max_cutoff_ms=None, max_gap_ms=None, time_uncertainty_ms=None, min_off_ms=None)
    raise ValueError(f"Unknown bench stage {name}")


def worksheet(name, board):
    row = dict(cube_id=board, plan_sha256=None, date=None, instrument=None)
    if name in ("power", "manual"):
        row["measured_v"] = stage_plan(name)["limits_v"]
        if name == "power":
            row.update(h2=None, external_power_connected=None, u10_enable_circuit=None)
        else:
            row.update(entry=None, automatic_reset=None, rtc_int_r58_circuit=None, rom_sha256=None,
                       reset_release_ms=[None]*2, simultaneous_measurement_ms=[None]*2)
    elif name == "rtc":
        row.update(status_sha256=dict(before=None, after=None), reference_clock=None, reference_ms=None,
                   uncertainty_ms=None, power_off_ms=None, power_off_uncertainty_ms=None)
    elif name in ("sensor", "bus"):
        row.update(status_sha256=dict(before=None, lost=None, after=None), intervention=None, sensor_id=None,
                   descriptor_sha256=dict(before=None, after=None), reconnect_uptime_ms=[None]*2)
    elif name == "ota":
        row.update(receipt_sha256=dict(before=None, failed=None, recovered=None), candidate_sha256=None,
                   sender_sha256=None, trace_sha256=None, before_ms=[None]*2, interrupt_ms=[None]*2,
                   failed_ms=[None]*2, recovered_ms=[None]*2)
    elif name == "reset":
        row.update(stage_plan(name), reset_reason=None, reset_release_ms=[None]*2, trace_sha256=None)
        for key in ("before", "after"):
            row[key] = dict(sha256=None, capture_ms=[None]*2, boot_session_id=None)
    elif name in ("FAN1", "FAN2"):
        row.update(fan=name, boot_session_id=None, intervention=None, load=None, loss_ms=[None]*2, trace_sha256=None)
        for key in ("before", "running", "fault"):
            row[key] = dict(sha256=None, capture_ms=[None]*2)
    return row


def require_development(image):
    if release_version(image.get("firmware_version"))[0] != "beta" or "ota_publisher_ed25519" in image:
        raise ValueError("Select the regular grova_founder_s3 development application")


def prepare(root, application, board, revision):
    if not bench.CUBE_ID.fullmatch(board):
        raise ValueError("Expected the commissioned Founder board ID")
    validate_chip_revision(revision)
    # Copy exactly the verified bytes. Never enumerate the build directory.
    data = read_ota_image(bench.local(application))
    image = verify_ota_image_data(data, "firmware.bin", chip_revision=revision)
    require_development(image)
    plan = dict(cube_id=board, chip_revision=revision, application_sha256=image["application_sha256"], fixture=None)
    plan.update({name: stage_plan(name) for name in bench.STAGES})
    sheets = root / "worksheets"
    files = {root / "firmware.bin": data, root / "plan.json": plan, sheets / "README.md": INSTRUCTIONS.encode()}
    files.update({sheets / (name + ".json"): worksheet(name, board) for name in bench.STAGES})
    # Reserve a new directory. Roll back only entries created here on an interrupted write.
    with ExitStack() as cleanup:
        for directory in (root, sheets):
            directory.mkdir(mode=0o700)
            cleanup.callback(directory.rmdir)
        for path, content in files.items():
            with path.open("xb") as stream:
                cleanup.callback(path.unlink, missing_ok=True)
                stream.write(content if isinstance(content, bytes) else (json.dumps(content, indent=2) + "\n").encode())
        cleanup.pop_all()
    return dict(status="DRAFT", physical_acceptance="OPEN", cube_id=board, **image)


def check_trace_plan(name, plan):
    gap, skew = map(measurement, (plan["max_gap_ms"], plan["time_uncertainty_ms"]))
    if skew < 0 or gap <= 2 * skew:
        raise ValueError("The sampling gap must exceed twice the nonnegative timestamp uncertainty")
    if name in ("reset", "ota"):
        channels = plan["channels"]
        if not isinstance(channels, dict) or channels.keys() != FOUNDER_OUTPUT_IDS:
            raise ValueError("Expected all seven output channels")
        for port, levels in channels.items():
            if not isinstance(levels, list) or len(levels) != 3:
                raise ValueError(f"Expected three threshold fields for {port}")
            off, on, error = map(measurement, levels)
            if off == on or error < 0:
                raise ValueError(f"Invalid OFF, ON or absolute error for {port}")
        if measurement(plan["min_pulse_ms"]) <= 2 * skew:
            raise ValueError("Minimum pulse must exceed twice the timestamp uncertainty")
        if name == "ota" and plan["slot"] not in OTA_SLOTS:
            raise ValueError("Expected the original OTA slot")
    else:
        levels = plan["levels_pct"]
        if not isinstance(levels, list) or len(levels) != 3:
            raise ValueError("Expected OFF, ON and absolute error for the measured duty")
        off, on, error = map(measurement, levels)
        if not 0 <= off < on <= 100 or not 0 <= error <= 100:
            raise ValueError("Invalid percentage thresholds")
        if min(measurement(plan["max_cutoff_ms"]), measurement(plan["min_off_ms"])) <= 0:
            raise ValueError("Expected positive cutoff limit and OFF interval")


def check_stage_plan(name, plan):
    if not isinstance(plan, dict) or plan.keys() != stage_plan(name).keys():
        raise ValueError("Missing or unexpected plan fields")
    if name in ("power", "manual"):
        bench.voltage_bands(plan["limits_v"], bench.RAILS if name == "power" else bench.STRAPS)
    elif name == "rtc":
        integer(plan["min_duration_ms"], 1, MAX_INTERVAL_MS, "min_duration_ms")
        integer(plan["max_error_ms"], 0, MAX_INTERVAL_MS, "max_error_ms")
    elif name in ("sensor", "bus"):
        bench.require_text(plan, "source", "signal")
        match = SOURCE.fullmatch(plan["source"])
        if (not match or int(match[3], 16) not in ADDRESSES.get(match[1], ())
                or plan["signal"] not in PHYSICAL_SIGNALS or match[1] not in PHYSICAL_SIGNALS[plan["signal"]][1]):
            raise ValueError("Select a supported physical source, lane, address and signal")
        for field in ("max_loss_to_sample_ms", "max_reconnect_to_sample_ms"):
            integer(plan[field], 1, UINT32_MAX, field)
    else:
        check_trace_plan(name, plan)


def preflight(root, board, revision, stages=None):
    plan, digest, image, _ = bench.load_plan(root, board)
    require_development(image)
    if validate_chip_revision(revision) != plan["chip_revision"]:
        raise ValueError("Chip revision differs from the selected board")
    selected = list(stages or bench.STAGES)
    for name in selected:
        try:
            check_stage_plan(name, plan.get(name))
        except (ValueError, TypeError) as error:
            raise ValueError(f"{name}: {error}") from error
    return dict(status="PLAN_VALID", physical_acceptance="OPEN", cube_id=board, checked_stages=selected,
                plan_sha256=digest, **image)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    actions = parser.add_subparsers(dest="action", required=True)
    init = actions.add_parser("init", help="Create a new private archive and empty worksheets")
    check = actions.add_parser("preflight", help="Check the plan and image without writing any files")
    for action in (init, check):
        action.add_argument("folder", type=Path)
        action.add_argument("--board-id", required=True)
        action.add_argument("--chip-revision", type=int, required=True)
    init.add_argument("--application", type=Path, required=True, help="Local development firmware.bin")
    check.add_argument("--stage", choices=bench.STAGES, action="append", help="Check only these stages (repeatable)")
    args = parser.parse_args()
    try:
        if args.action == "init":
            report = prepare(args.folder, args.application, args.board_id, args.chip_revision)
        else:
            report = preflight(args.folder, args.board_id, args.chip_revision, args.stage)
    except bench.ARCHIVE_ERRORS as error:
        parser.exit(2, f"Invalid bench preparation: {error}\n")
    print(json.dumps(report, indent=2))


if __name__ == "__main__":
    main()
