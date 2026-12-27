"""Validate journal entries and replay the recorded phase clock without executing any actions."""

from bisect import bisect_right
import re
from typing import NamedTuple, Optional

from soak_schema import CUBE_ID, SHA256_HEX

KINDS = ("opening", "watering", "note")
SQLITE_INT_MAX = 2**63 - 1


def valid_epoch(value):
    return type(value) is int and 0 <= value <= SQLITE_INT_MAX


def validate_cycle(title, start, cube_id, phases):
    if not isinstance(title, str) or not title.strip() or len(title) > 160 or not valid_epoch(start):
        raise ValueError("Supply a cycle title and a nonnegative start epoch")
    if cube_id is not None and (not isinstance(cube_id, str) or not CUBE_ID.fullmatch(cube_id)):
        raise ValueError("Expected a Founder cube ID")
    if len(phases) > 16 or len({name for name, _ in phases}) != len(phases):
        raise ValueError("Use at most 16 distinct phase names")
    for name, duration in phases:
        if (not isinstance(name, str) or not name.strip() or not name.isprintable() or len(name) > 80
                or type(duration) is not int or not 0 <= duration <= 366 * 86400):
            raise ValueError("Each phase needs a name and a minimum active duration of 0 to 366 days")


def validate_observation(epoch, kind, note, attachment, event_id):
    if (not valid_epoch(epoch) or kind not in KINDS or not isinstance(note, str) or len(note) > 2048
            or (attachment is not None and (not isinstance(attachment, str) or len(attachment) > 1024))):
        raise ValueError("Invalid observation time, kind or text")
    if kind == "note" and not note.strip():
        raise ValueError("Supply the text for this note")
    if event_id is not None and (not isinstance(event_id, str) or not re.fullmatch(r"[A-Za-z0-9._-]{1,80}", event_id)):
        raise ValueError("Use 1 to 80 letters, digits, dots, underscores or hyphens for the event ID")


class PhaseHistory(NamedTuple):
    plan: list
    profile: Optional[dict]
    periods: list
    revision: int
    as_of: int
    state: str


def replay_phases(db, phases, start, end, profile, changes):
    """Check the clock once, collecting individual changes only for the private summary."""
    cursor = db.execute("SELECT revision,epoch,action,position,active_s,paused FROM phase_changes ORDER BY revision")
    if next(cursor, None) != (0, start, "start", 1, 0, 0):
        raise ValueError("Invalid initial phase")
    if changes is not None:
        changes.append(dict(revision=0, epoch_s=start, action="start", position=1))
    revision = 0
    periods = []
    pos, active, paused = 1, 0, False
    first = previous = start
    for rev, epoch, action, saved_pos, saved_active, saved_pause in cursor:
        if (rev != revision + 1 or not valid_epoch(epoch) or epoch < previous or (end is not None and epoch > end)):
            raise ValueError("Invalid phase revision or date")
        if not paused:
            active += epoch - previous
        if action == "next" and not paused and pos < len(phases) and active >= phases[pos - 1][1]:
            periods.append(dict(name=phases[pos - 1][0], start=first, until=epoch, active_s=active))
            pos, active, first = pos + 1, 0, epoch
        elif action == ("resume" if paused else "pause"):
            paused = not paused
        else:
            raise ValueError("Invalid phase transition")
        if (saved_pos, saved_active, saved_pause) != (pos, active, int(paused)):
            raise ValueError("Inconsistent phase clock")
        if changes is not None:
            changes.append(dict(revision=rev, epoch_s=epoch, action=action, position=pos))
        revision, previous = rev, epoch
    if end is not None and not paused:
        active += end - previous
    periods.append(dict(name=phases[pos - 1][0], start=first, until=None if end is None else end + 1,
                        active_s=active))
    state = "closed" if end is not None else "paused" if paused else "running"
    return PhaseHistory(phases, profile, periods, revision, end if end is not None else previous, state)


def journal_tables(db, *, phase_only=False):
    """Require the keys that keep observation retries and phase changes unique after a restore."""
    objects = dict(db.execute("SELECT name,type FROM sqlite_schema "
                              "WHERE type!='index' AND name NOT GLOB 'sqlite_*'"))
    if phase_only:
        objects = {name: kind for name, kind in objects.items()
                   if name in ("cycle", "phases", "phase_changes", "phase_profile")}
    keys = {"cycle": "id", "observations": "id", "observation_ids": "event_id",
            "phases": "position", "phase_changes": "revision"}
    if (set(objects) - keys.keys() - {"phase_profile"} or any(t != "table" for t in objects.values())
            or ("phases" in objects) != ("phase_changes" in objects)):
        raise ValueError("Unexpected cycle journal schema")
    for table in keys.keys() & objects.keys():
        primary = [name for name, in db.execute("SELECT name FROM pragma_table_info(?) WHERE pk>0", (table,))]
        if primary != [keys[table]]:
            raise ValueError("Missing or invalid journal primary key")
    if "observation_ids" in objects:
        indexes = db.execute("SELECT name FROM pragma_index_list('observation_ids') WHERE [unique]=1 AND partial=0")
        if not any(db.execute("SELECT name FROM pragma_index_info(?)", row).fetchall() == [("observation_id",)]
                   for row in indexes):
            raise ValueError("Missing unique observation ID link")
    return objects


def cycle_record(db, *, share=False):
    columns = "id,NULL,start,end,NULL" if share else "id,title,start,end,cube_id"
    cycles = db.execute(f"SELECT {columns} FROM cycle").fetchmany(2)
    if len(cycles) != 1 or cycles[0][0] != 1:
        raise ValueError("Expected one cycle record")
    _, title, start, end, cube = cycles[0]
    if not valid_epoch(start) or (end is not None and (not valid_epoch(end) or end < start)):
        raise ValueError("Invalid cycle dates")
    return title, start, end, cube


def phase_history(db, cycle, *, objects=None, changes=None):
    """Read a consistent plan and its history, without fetching observations."""
    if objects is None:
        objects = journal_tables(db, phase_only=True)
    title, start, end, cube = cycle
    phases = []
    if "phases" in objects:
        rows = db.execute("SELECT position,name,minimum_s FROM phases ORDER BY position").fetchmany(17)
        if not rows or any(pos != i for i, (pos, _, _) in enumerate(rows, 1)):
            raise ValueError("Invalid phase positions")
        phases = [(name, minimum) for _, name, minimum in rows]
    validate_cycle(title, start, cube, phases)
    profile = None
    if "phase_profile" in objects:
        rows = db.execute("SELECT id,version,sha256 FROM phase_profile").fetchmany(2)
        if (not phases or len(rows) != 1 or not all(isinstance(s, str) and s for s in rows[0])
                or not SHA256_HEX.fullmatch(rows[0][2])):
            raise ValueError("Invalid phase profile")
        profile = dict(zip(("id", "version", "sha256"), rows[0]))
    if not phases:
        return None
    return replay_phases(db, phases, start, end, profile, changes)


def journal_details(db):
    """Read one consistent journal. Keep private observations and attachment references out of the result."""
    objects = journal_tables(db)
    cycle = cycle_record(db)
    _, start, end, cube = cycle
    history = phase_history(db, cycle, objects=objects)
    periods = history.periods if history else []
    starts = [period["start"] for period in periods]
    for period in periods:
        period["watering_events"] = 0
    with_ids = "observation_ids" in objects
    if with_ids and db.execute("SELECT 1 FROM observation_ids i LEFT JOIN observations o ON o.id=i.observation_id "
                               "WHERE o.id IS NULL OR i.event_id IS NULL LIMIT 1").fetchone():
        raise ValueError("Invalid observation ID link")
    query = "SELECT epoch,kind,note,attachment," + (
        "i.event_id FROM observations o LEFT JOIN observation_ids i ON i.observation_id=o.id"
        if with_ids else "NULL FROM observations")
    counts = dict.fromkeys(KINDS, 0)
    for epoch, kind, note, attachment, event_id in db.execute(query):
        validate_observation(epoch, kind, note, attachment, event_id)
        if epoch < start or (end is not None and epoch > end):
            raise ValueError("Observation outside cycle")
        counts[kind] += 1
        if kind == "watering" and periods:
            periods[bisect_right(starts, epoch) - 1]["watering_events"] += 1
    return dict(start=start, end=end, cube_id=cube, phases=periods, counts=counts)
