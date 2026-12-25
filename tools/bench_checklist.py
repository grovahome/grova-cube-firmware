"""List unfinished Founder plans and missing local originals without grading measurements."""

import stat

from bench_plan import check_stage_plan, needs_descriptors, require_text, stage_plan


def stage_files(name, section):
    yield "record.json"
    if name == "manual":
        yield "rom.log"
    elif name in ("rtc", "reset"):
        yield from ("before.json", "after.json")
        if name == "reset":
            yield "outputs.csv"
    elif name in ("sensor", "bus"):
        yield from ("before.json", "lost.json", "after.json")
        if isinstance(section, dict) and needs_descriptors(section.get("source")):
            yield from ("before-descriptors.json", "after-descriptors.json")
    elif name in ("FAN1", "FAN2"):
        yield from ("before.json", "running.json", "fault.json", "trace.csv")
    elif name == "ota":
        yield from ("backup.zip", "before.json", "failed.json", "recovered.json",
                    "candidate.bin", "sender.log", "outputs.csv")
    elif name != "power":
        raise ValueError(f"Unknown bench stage {name}")


def blank(value):
    return value is None or isinstance(value, str) and not value.strip()


def missing_fields(path, template, value):
    """Keep a pair or triple together, as it appears on the worksheet."""
    if isinstance(template, dict) and isinstance(value, dict):
        for key, child in template.items():
            yield from missing_fields(f"{path}.{key}", child, value.get(key))
    elif isinstance(template, list) and isinstance(value, list):
        if len(value) < len(template) or any(blank(item) for item in value):
            yield path
    elif blank(value):
        yield path


def inventory(root, plan, stages):
    missing, invalid, fields, errors = [], [], [], {}
    try:
        require_text(plan, "fixture")
    except ValueError as error:
        fields.append("fixture")
        errors["fixture"] = str(error)
    for name in stages:
        section = plan.get(name)
        try:
            check_stage_plan(name, section)
        except ValueError as error:
            errors[name] = str(error)
            fields.extend(missing_fields(name, stage_plan(name), section))

        # Inspect only the named files. Never descend into a linked stage or
        # open a trace, a device log or a backup for this checklist.
        folder = root / name
        if folder.is_symlink() or (folder.exists() and not folder.is_dir()):
            invalid.append(name)
            continue
        for filename in stage_files(name, section):
            relative = f"{name}/{filename}"
            try:
                details = (folder / filename).lstat()
            except FileNotFoundError:
                missing.append(relative)
            else:
                if not stat.S_ISREG(details.st_mode) or not details.st_size:
                    invalid.append(relative)
    return {"checklist_status": "INCOMPLETE" if errors or missing or invalid else "FILES_PRESENT",
            "plan_errors": errors, "missing_plan_fields": fields, "missing_files": missing,
            "invalid_paths": invalid}
