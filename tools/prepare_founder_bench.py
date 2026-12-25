"""Prepare and preflight a local Founder development bench plan. Never create observations."""

import argparse
from contextlib import ExitStack
import json
from pathlib import Path

import check_founder_bench as bench
from bench_plan import check_stage_plan, check_trace_plan, stage_plan
from firmware_image import read_ota_image, validate_chip_revision, verify_ota_image_data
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
   check_founder_bench.py mit --checklist zeigt fehlende Dateien und
   offene Planfelder. Für die Auswertung --checklist weglassen und mit
   --expect-plan-sha256 die separat gesicherte Prüfsumme angeben.
   Die Hardwareabnahme bleibt offen.
"""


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


def preflight(root, board, revision, stages=None):
    plan, digest, image, _ = bench.load_plan(root, board)
    require_development(image)
    if validate_chip_revision(revision) != plan["chip_revision"]:
        raise ValueError("Chip revision differs from the selected board")
    selected = list(stages or bench.STAGES)
    if len(set(selected)) != len(selected):
        raise ValueError("Select each bench stage at most once")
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
