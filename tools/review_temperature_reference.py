"""Propose and review an offline temperature comparison reference for the current UTC half-hour."""

import argparse
from contextlib import closing
import hashlib
import json
import math
import os
from pathlib import Path
import sqlite3
import time
from tempfile import TemporaryDirectory

from record_soak import parse_controller_json
from temperature_baseline import baseline, WINDOW


REVIEW_DB_ID = 0x47525431


def proposal_id(result):
    unsigned = {k: v for k, v in result.items() if k != "id"}
    canonical = json.dumps(unsigned, sort_keys=True, separators=(",", ":"), allow_nan=False)
    return hashlib.sha256(canonical.encode()).hexdigest()


def proposal(archive, cube, source, max_spread, now):
    if not math.isfinite(max_spread) or max_spread < 0:
        raise ValueError("Choose a finite nonnegative maximum spread in degrees Celsius")
    start = now - now % WINDOW
    evidence = baseline(archive, cube, source, start, now)
    result = {"version": 1, "parameter": "analysis_reference_c", "evidence": evidence,
              "max_spread_c": max_spread, "valid_until_epoch": start + WINDOW}
    if evidence["qualified_days"] < 5:
        result["status"] = "insufficient_days"
    elif evidence["prior_days"][-1]["mean_c"] is None:
        result["status"] = "missing_previous_day"
    else:
        low, high = evidence["qualified_day_mean_range_c"]
        if high - low > max_spread:
            result["status"] = "conflicting_days"
        else:
            result.update(status="proposed", proposed_value_c=evidence["reference_c"])
            result["id"] = proposal_id(result)
    return result


def read_review(raw, cube, source, block):
    """Check the stored proposal independently of today's archive retention."""
    if not isinstance(raw, str):
        raise ValueError("Expected a temperature review receipt")
    receipt = parse_controller_json(raw)
    if not isinstance(receipt, dict) or set(receipt) != {"decision", "reviewed_epoch", "proposal"}:
        raise ValueError("Invalid temperature review receipt")
    reviewed = receipt["reviewed_epoch"]
    if (receipt["decision"] not in ("accept", "reject") or type(block) is not int or block % WINDOW or
            type(reviewed) is not int or not block <= reviewed < block + WINDOW):
        raise ValueError("Invalid decision or review timestamp")
    saved = receipt["proposal"]
    if not isinstance(saved, dict) or not isinstance(saved.get("evidence"), dict):
        raise ValueError("Missing reviewed temperature evidence")
    evidence = saved["evidence"]
    if (saved.get("status") != "proposed" or saved.get("version") != 1 or
            saved.get("parameter") != "analysis_reference_c" or saved.get("valid_until_epoch") != block + WINDOW or
            evidence.get("cube_id") != cube or evidence.get("source") != source or
            evidence.get("utc_block_start_epoch") != block or evidence.get("evaluation_epoch") != block or
            type(saved.get("proposed_value_c")) not in (int, float) or
            saved["proposed_value_c"] != evidence.get("reference_c") or
            saved.get("id") != proposal_id(saved)):
        raise ValueError("Stored proposal differs from its journal row or reviewed evidence")
    return receipt


def history(path, cube, source, block=None):
    if not path.exists():
        return []
    with closing(sqlite3.connect(path.resolve().as_uri() + "?mode=ro", uri=True)) as db:
        if db.execute("PRAGMA application_id").fetchone()[0] != REVIEW_DB_ID:
            raise ValueError("Expected a temperature review journal")
        query = "SELECT block,receipt FROM reviews WHERE cube=? AND source=?"
        args = (cube, source)
        if block is not None:
            query += " AND block=?"
            args += (block,)
        return [read_review(raw, cube, source, start) for start, raw in db.execute(query + " ORDER BY block", args)]


def create_journal(path):
    if path.exists():
        return
    with TemporaryDirectory(dir=path.parent) as directory:
        stage = Path(directory) / "reviews.sqlite"
        os.close(os.open(stage, os.O_CREAT | os.O_EXCL | os.O_WRONLY, 0o600))
        with closing(sqlite3.connect(stage)) as db, db:
            db.execute(f"PRAGMA application_id={REVIEW_DB_ID}")
            db.execute("CREATE TABLE reviews(cube TEXT,source TEXT,block INTEGER,receipt TEXT NOT NULL,"
                       "PRIMARY KEY(cube,source,block))")
        try:
            os.link(stage, path)
        except FileExistsError:
            pass  # Another reviewer created the journal first.


def decide(path, result, expected, decision, clock=time.time):
    if result.get("id") != expected or result["status"] != "proposed" or proposal_id(result) != expected:
        raise ValueError("Proposal expired, evidence changed or proposal unavailable")
    evidence = result["evidence"]
    key = (evidence["cube_id"], evidence["source"], evidence["utc_block_start_epoch"])
    if not key[2] <= int(clock()) < result["valid_until_epoch"]:
        raise ValueError("Outside the proposal's UTC half-hour")
    if decision not in ("accept", "reject"):
        raise ValueError("Expected an explicit accept or reject decision")
    create_journal(path)
    with closing(sqlite3.connect(path.resolve().as_uri() + "?mode=rw", uri=True)) as db, db:
        db.execute("BEGIN IMMEDIATE")
        now = int(clock())
        if not key[2] <= now < result["valid_until_epoch"]:
            raise ValueError("Outside the proposal's UTC half-hour")
        app_id = db.execute("PRAGMA application_id").fetchone()[0]
        if app_id != REVIEW_DB_ID:
            raise ValueError("Expected a temperature review journal")
        previous = db.execute("SELECT receipt FROM reviews WHERE cube=? AND source=? AND block=?", key).fetchone()
        if previous:
            receipt = read_review(previous[0], *key)
            if receipt["decision"] == decision and receipt["proposal"]["id"] == expected:
                return receipt
            raise ValueError("A different decision already exists for this Core, source and half-hour")
        receipt = {"decision": decision, "reviewed_epoch": now, "proposal": result}
        db.execute("INSERT INTO reviews VALUES(?,?,?,?)", (*key, json.dumps(receipt, allow_nan=False)))
        return receipt


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("action", choices=("preview", "accept", "reject", "history"))
    parser.add_argument("--cube-id", required=True)
    parser.add_argument("--source", required=True)
    parser.add_argument("--archive", type=Path)
    parser.add_argument("--max-spread-c", type=float)
    parser.add_argument("--reviews", type=Path)
    parser.add_argument("--id", help="Exact ID returned by preview")
    args = parser.parse_args()
    try:
        if args.action == "history":
            if not args.reviews:
                parser.error("history requires --reviews")
            result = history(args.reviews, args.cube_id, args.source)
        else:
            if args.archive is None or args.max_spread_c is None:
                parser.error("Supply --archive and --max-spread-c")
            result = proposal(args.archive, args.cube_id, args.source, args.max_spread_c, int(time.time()))
            if args.action == "preview" and args.reviews:
                prior = history(args.reviews, args.cube_id, args.source, result["evidence"]["utc_block_start_epoch"])
                if prior:
                    receipt = prior[0]
                    reviewed = receipt["proposal"]
                    if result.get("id") == reviewed["id"]:
                        result.update(status="already_reviewed", decision=receipt["decision"], reviewed_id=reviewed["id"])
                    else:
                        result.update(current_status=result["status"], status="prior_review_differs",
                                      prior_review={"id": reviewed["id"], "decision": receipt["decision"],
                                                    "value_c": reviewed["proposed_value_c"],
                                                    "reviewed_epoch": receipt["reviewed_epoch"]})
            elif args.action != "preview":
                if not args.reviews or not args.id:
                    parser.error("A decision requires --reviews and --id")
                if args.reviews.exists() and args.reviews.samefile(args.archive):
                    parser.error("Use a separate file for the review journal")
                result = decide(args.reviews, result, args.id, args.action)
        print(json.dumps(result, indent=2, allow_nan=False))
    except (ValueError, OSError, sqlite3.Error) as error:
        parser.exit(1, f"{error}\n")


if __name__ == "__main__":
    main()
