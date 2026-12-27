"""Keep a private, local journal for one Founder cycle per SQLite file."""

import argparse
from contextlib import closing
import hashlib
import json
from pathlib import Path
import sqlite3

from journal_validation import (KINDS, SQLITE_INT_MAX, journal_details, valid_epoch, validate_cycle,
                                validate_observation)
from local_sqlite import new_database


JOURNAL_ID = 0x47524A31


def initialize(path, title, start, cube_id=None, phases=(), profile=None):
    validate_cycle(title, start, cube_id, phases)
    with new_database(path) as candidate:
        with closing(sqlite3.connect(candidate)) as db, db:
            db.execute("BEGIN IMMEDIATE")
            db.execute(f"PRAGMA application_id={JOURNAL_ID}")
            db.execute("CREATE TABLE cycle(id INTEGER PRIMARY KEY CHECK(id=1), "
                       "title TEXT NOT NULL, start INTEGER NOT NULL, end INTEGER, cube_id TEXT)")
            db.execute("INSERT INTO cycle VALUES(1,?,?,NULL,?)", (title, start, cube_id))
            db.execute("CREATE TABLE observations(id INTEGER PRIMARY KEY, epoch INTEGER NOT NULL, "
                       "kind TEXT NOT NULL, note TEXT NOT NULL, attachment TEXT)")
            if phases:
                db.execute("CREATE TABLE phases(position INTEGER PRIMARY KEY, name TEXT NOT NULL, minimum_s INTEGER NOT NULL)")
                db.executemany("INSERT INTO phases VALUES(?,?,?)",
                               [(i, name, duration) for i, (name, duration) in enumerate(phases, 1)])
                db.execute("CREATE TABLE phase_changes(revision INTEGER PRIMARY KEY, epoch INTEGER NOT NULL, "
                           "action TEXT NOT NULL, position INTEGER NOT NULL, active_s INTEGER NOT NULL, paused INTEGER NOT NULL)")
                if profile is not None:
                    db.execute("CREATE TABLE phase_profile(id TEXT NOT NULL, version TEXT NOT NULL, sha256 TEXT NOT NULL)")
                    db.execute("INSERT INTO phase_profile VALUES(?,?,?)", profile)
                db.execute("INSERT INTO phase_changes VALUES(0,?,'start',1,0,0)", (start,))


def connect(path, *, write=False):
    mode = "rw" if write else "ro"
    db = sqlite3.connect(path.resolve().as_uri() + "?mode=" + mode, uri=True)
    try:
        db.execute("BEGIN IMMEDIATE" if write else "BEGIN")
        if db.execute("PRAGMA application_id").fetchone()[0] != JOURNAL_ID:
            raise ValueError("Expected a GROVA cycle journal")
    except BaseException:
        db.close()
        raise
    return db


def copy_journal(path, destination):
    """Both backup and restore publish an independent, checked copy to a new path."""
    with new_database(destination, path) as pending:
        with closing(sqlite3.connect(pending)) as target:
            with closing(connect(path)) as source:
                source.backup(target, pages=128)
            target.execute("PRAGMA trusted_schema=OFF")
            target.execute("PRAGMA journal_mode=DELETE")
            if target.execute("PRAGMA integrity_check(1)").fetchone() != ("ok",):
                raise ValueError("Cycle journal failed SQLite integrity verification")
            details = journal_details(target)
    return {"state": "open" if details["end"] is None else "closed",
            "observations": sum(details["counts"].values()), "phases_started": len(details["phases"])}


def observe(path, epoch, kind, note, attachment=None, *, event_id=None):
    validate_observation(epoch, kind, note, attachment, event_id)
    with closing(connect(path, write=True)) as db, db:
        if event_id is not None:
            db.execute("CREATE TABLE IF NOT EXISTS observation_ids(event_id TEXT PRIMARY KEY, "
                       "observation_id INTEGER NOT NULL UNIQUE REFERENCES observations(id))")
            recorded = db.execute("SELECT epoch,kind,note,attachment FROM observation_ids "
                                  "JOIN observations ON observations.id=observation_id WHERE event_id=?",
                                  (event_id,)).fetchone()
            if recorded is not None:
                if recorded != (epoch, kind, note, attachment):
                    raise ValueError("The event ID already belongs to a different observation")
                return
        start, end = db.execute("SELECT start,end FROM cycle WHERE id=1").fetchone()
        if end is not None or epoch < start:
            raise ValueError("The observation must belong to an open cycle")
        cursor = db.execute("INSERT INTO observations(epoch,kind,note,attachment) VALUES(?,?,?,?)",
                            (epoch, kind, note, attachment))
        if event_id is not None:
            db.execute("INSERT INTO observation_ids VALUES(?,?)", (event_id, cursor.lastrowid))


def load_phase_plan(path):
    from validate_profiles import decode_profile, profile_validator, read_profile_bytes, validate_profile
    try:
        from jsonschema import ValidationError
    except ImportError as error:
        raise ValueError("Profile plan import requires the jsonschema dependency used by validate_profiles.py") from error
    raw = read_profile_bytes(path)
    try:
        profile = decode_profile(raw)
        validate_profile(profile, profile_validator())
    except (ValidationError, ValueError) as error:
        raise ValueError("Invalid portable phase profile") from error
    if not profile.get("phases"):
        raise ValueError("Select a schema 2 profile with a phase plan")
    return ([(phase["id"], int(phase["minimum_active_s"])) for phase in profile["phases"]],
            (profile["id"], profile["version"], hashlib.sha256(raw).hexdigest()))


def has_phases(db):
    return db.execute("SELECT 1 FROM sqlite_master WHERE type='table' AND name='phases'").fetchone() is not None


def phase_state(db, at=None):
    if not has_phases(db):
        raise ValueError("This journal has no phase plan")
    rev, epoch, pos, active, paused, name, minimum, next_name = db.execute(
        "SELECT revision,epoch,p.position,active_s,paused,p.name,p.minimum_s,n.name FROM phase_changes c "
        "JOIN phases p ON p.position=c.position LEFT JOIN phases n ON n.position=p.position+1 "
        "ORDER BY revision DESC LIMIT 1").fetchone()
    end, = db.execute("SELECT end FROM cycle WHERE id=1").fetchone()
    if at is None:
        at = end if end is not None else epoch
    if at < epoch or (end is not None and at < end):
        raise ValueError("Phase status requires a time at or after the latest recorded change")
    at = end if end is not None else at
    active += 0 if paused else at - epoch
    state = "closed" if end is not None else "paused" if paused else "running"
    remaining = max(0, minimum - active)
    # Project from the requested time only while the clock is running.
    # Both the timestamp and the next revision must fit a recorded change.
    earliest = at + remaining
    if state != "running" or next_name is None or rev >= SQLITE_INT_MAX or earliest > SQLITE_INT_MAX:
        earliest = None
    return dict(revision=rev, position=pos, name=name, minimum_active_s=minimum, active_s=active,
                state=state, as_of_epoch_s=at, remaining_active_s=remaining, next_name=next_name,
                can_advance=earliest == at, earliest_next_epoch_s=earliest)


def change_phase(path, action, epoch, expected):
    if (action not in ("pause", "resume", "next") or not valid_epoch(expected)
            or expected == SQLITE_INT_MAX or not valid_epoch(epoch)):
        raise ValueError("Invalid phase action, time or expected revision")
    with closing(connect(path, write=True)) as db, db:
        if not has_phases(db):
            raise ValueError("This journal has no phase plan")
        prior = db.execute("SELECT action,epoch FROM phase_changes WHERE revision=?", (expected + 1,)).fetchone()
        if prior == (action, epoch):
            return {"revision": expected + 1, "action": action, "epoch_s": epoch}
        state = phase_state(db, epoch)
        if state["state"] == "closed" or expected != state["revision"]:
            raise ValueError("Phase revision changed or cycle closed")
        pos, active = state["position"], state["active_s"]
        paused = state["state"] == "paused"
        if action == "next":
            if not state["can_advance"]:
                if paused or state["remaining_active_s"]:
                    raise ValueError("Resume the phase and meet its minimum active duration first")
                raise ValueError("Already in the last phase; finish the cycle explicitly")
            pos, active = pos + 1, 0
        elif (action == "pause") == paused:
            raise ValueError("Phase is already in the requested state")
        db.execute("INSERT INTO phase_changes VALUES(?,?,?,?,?,?)",
                   (expected + 1, epoch, action, pos, active, int(action == "pause")))
        return {"revision": expected + 1, "action": action, "epoch_s": epoch}


def finish(path, epoch):
    if not valid_epoch(epoch):
        raise ValueError("Invalid cycle end")
    with closing(connect(path, write=True)) as db, db:
        start, end = db.execute("SELECT start,end FROM cycle WHERE id=1").fetchone()
        latest, = db.execute("SELECT max(epoch) FROM observations").fetchone()
        if has_phases(db):
            phase_state(db, epoch)
        if end is not None or epoch < max(start, latest or start):
            raise ValueError("The end must close an open cycle after all observations")
        db.execute("UPDATE cycle SET end=? WHERE id=1", (epoch,))


def summary(path, *, share=False):
    with closing(connect(path)) as db:
        cycle = db.execute("SELECT title,start,end,cube_id FROM cycle WHERE id=1").fetchone()
        if cycle is None:
            raise ValueError("Missing cycle record")
        title, start, end, cube = cycle
        if type(start) is not int or start < 0 or (end is not None and (type(end) is not int or end < start)):
            raise ValueError("Invalid cycle dates")
        counts = dict.fromkeys(KINDS, 0)
        # Validate every stored epoch while counting, including rows between
        # valid endpoints. Shared exports never need note or attachment text.
        totals = db.execute("SELECT kind,count(*),min(epoch),max(epoch),sum(typeof(epoch) != 'integer') "
                            "FROM observations GROUP BY kind")
        for kind, count, first, last, invalid in totals:
            if invalid or first < start or (end is not None and last > end):
                raise ValueError("Observation time outside the cycle or invalid")
            if kind not in counts:
                raise ValueError("Unsupported observation kind in journal")
            counts[kind] = count
        result = {"schema": 1, "state": "open" if end is None else "closed",
                  "duration_s": None if end is None else end - start, "counts": counts}
        if not share:
            result.update(title=title, start_epoch_s=start, end_epoch_s=end)
            if has_phases(db):
                if db.execute("SELECT 1 FROM sqlite_master WHERE type='table' AND name='phase_profile'").fetchone():
                    row = db.execute("SELECT id,version,sha256 FROM phase_profile").fetchone()
                    result["phase_profile"] = dict(zip(("id", "version", "sha256"), row))
                result["phase_state"] = phase_state(db)
                result["phase_plan"] = [dict(position=i, name=name, minimum_active_s=duration) for i, name, duration
                                        in db.execute("SELECT position,name,minimum_s FROM phases ORDER BY position")]
                result["phase_changes"] = [dict(revision=r, epoch_s=t, action=a, position=i) for r, t, a, i
                                           in db.execute("SELECT revision,epoch,action,position FROM phase_changes ORDER BY revision")]
            if cube is not None:
                result["cube_id"] = cube
            rows = db.execute("SELECT epoch,kind,note,attachment FROM observations ORDER BY epoch,id")
            result["observations"] = [dict(zip(("epoch_s", "kind", "note", "attachment"), row)) for row in rows]
        return result


def compare_cycles(paths):
    """Compare duration and counts even when no archive or board was recorded."""
    cycles = []
    for path in paths:
        item = summary(path, share=True)
        if item["state"] != "closed":
            raise ValueError("Compare only completed cycles")
        row = dict(duration_s=item["duration_s"], counts=item["counts"])
        if cycles:
            baseline = cycles[0]
            row["difference_from_first"] = {
                "duration_s": row["duration_s"] - baseline["duration_s"],
                "counts": {kind: row["counts"][kind] - baseline["counts"][kind] for kind in KINDS},
            }
        cycles.append(row)
    if len(cycles) < 2:
        raise ValueError("Select at least two completed journals")
    return {"cycles": cycles}


def review_share(path, candidate):
    """Review the exact local file proposed for sharing without displaying its contents."""
    expected = summary(path, share=True)
    encoded = json.dumps(expected, ensure_ascii=True).encode("ascii")
    # No parsing of user-selected text. Extra fields, duplicate keys, a second
    # document or any private payload must fail, even if a JSON reader ignores it.
    try:
        if not candidate.is_file():
            raise ValueError("Select a regular summary file")
        with candidate.open("rb") as stream:
            data = stream.read(len(encoded) + 3)
    except OSError:
        raise ValueError("Cannot read the proposed summary file") from None
    if data not in (encoded, encoded + b"\n", encoded + b"\r\n"):
        raise ValueError("File differs from the current summary --share output")
    return {"sha256": hashlib.sha256(data).hexdigest(), "summary": expected}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    commands = parser.add_subparsers(dest="command", required=True)
    for action, description in (("backup", "Save a standalone private journal"),
                                ("restore", "Restore a private journal to a new file")):
        copy = commands.add_parser(action, help=description)
        copy.add_argument("journal", type=Path, help="Source journal or backup")
        copy.add_argument("destination", type=Path, help="New SQLite file")
    start = commands.add_parser("start")
    add = commands.add_parser("observe")
    end = commands.add_parser("finish")
    export = commands.add_parser("summary")
    compare = commands.add_parser("compare", help="Compare durations and counts against a completed cycle")
    compare.add_argument("baseline", type=Path)
    compare.add_argument("journals", type=Path, nargs="+")
    review = commands.add_parser("review-share", help="Compare a proposed local file with summary --share")
    phase = commands.add_parser("phase", help="Explicitly change the phase cursor in this local journal")
    phase.add_argument("--expected-revision", type=int, required=True)
    current = commands.add_parser("phase-status", help="Inspect the phase at a specified UTC epoch")
    for cmd in (start, add, end, export, current, phase, review):
        cmd.add_argument("journal", type=Path)
    review.add_argument("candidate", type=Path, help="Unedited output of summary --share")
    phase.add_argument("action", choices=("next", "pause", "resume"))
    start.add_argument("--title", required=True)
    start.add_argument("--cube-id", help="Pin this cycle to one controller for history comparisons")
    plan = start.add_mutually_exclusive_group()
    plan.add_argument("--phase-profile", type=Path, help="Copy a validated portable phase plan into the new journal")
    plan.add_argument("--phase", action="append", nargs=2, metavar=("NAME", "MINIMUM_SECONDS"), default=[])
    for cmd in (start, add, end, phase, current):
        cmd.add_argument("--epoch", type=int, required=True, help="UTC time in Unix seconds")
    add.add_argument("kind", choices=KINDS)
    add.add_argument("--note", default="")
    add.add_argument("--attachment", help="Private reference only, recorded verbatim")
    add.add_argument("--event-id", help="Reuse this private ID for retries of the same observation")
    export.add_argument("--share", action="store_true", help="Output only cycle state, duration and counts")
    args = parser.parse_args()
    try:
        if args.command in ("backup", "restore"):
            print(json.dumps(copy_journal(args.journal, args.destination)))
        elif args.command == "start":
            if args.phase_profile is not None:
                phases, profile = load_phase_plan(args.phase_profile)
            else:
                phases, profile = [(name, int(duration)) for name, duration in args.phase], None
            initialize(args.journal, args.title, args.epoch, args.cube_id, phases, profile)
        elif args.command == "observe":
            observe(args.journal, args.epoch, args.kind, args.note, args.attachment, event_id=args.event_id)
        elif args.command == "phase-status":
            with closing(connect(args.journal)) as db:
                print(json.dumps(phase_state(db, args.epoch)))
        elif args.command == "phase":
            print(json.dumps(change_phase(args.journal, args.action, args.epoch, args.expected_revision)))
        elif args.command == "finish":
            finish(args.journal, args.epoch)
        elif args.command == "compare":
            print(json.dumps(compare_cycles([args.baseline, *args.journals])))
        elif args.command == "review-share":
            print(json.dumps(review_share(args.journal, args.candidate)))
        else:
            print(json.dumps(summary(args.journal, share=args.share), ensure_ascii=True))
    except (OSError, ValueError, OverflowError, sqlite3.Error) as error:
        parser.exit(1, f"{error}\n")


if __name__ == "__main__":
    main()
