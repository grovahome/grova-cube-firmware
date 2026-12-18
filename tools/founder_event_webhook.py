"""Poll a Founder once and forward new warnings and recovery events to an opt-in webhook."""

import argparse
from contextlib import closing
import hashlib
from http.client import HTTPConnection, HTTPException, HTTPSConnection
import json
import math
import os
from pathlib import Path
import sqlite3
import time
from urllib.parse import urlsplit

from check_ota import get_status
from founder_mqtt_acl import validate_ids
from record_soak import BOOT_SESSION_HEX, FOUNDER_PROFILE

RECOVERIES = {"INPUT_RECOVERED", "LIMIT_CLEARED", "FALLBACK_ENDED", "NORMAL_CONFLICT_ENDED"}
KNOWN_WARNINGS = {"NORMAL_CONFLICT", "BOOT", "INPUT_LOST", "BELOW_MINIMUM", "ABOVE_MAXIMUM", "FALLBACK_REQUIRED", "FALLBACK_ACTIVE"}
STATE_DB_ID = 0x47574531
COOLDOWN_S = 60
MAX_ATTEMPTS = 4
DEVICES = ("dev1", "dev2", "dev3", "dev4", "dev5", "FAN1", "FAN2")


def snapshot(status, cube):
    if not isinstance(status, dict) or status.get("cube_id") != cube or status.get("hardware_profile") != FOUNDER_PROFILE:
        raise ValueError("Expected status from the selected Founder")
    boot = status.get("boot_session_id")
    log = status.get("event_log")
    if not isinstance(boot, str) or not BOOT_SESSION_HEX.fullmatch(boot) or not isinstance(log, dict):
        raise ValueError("Missing boot identity or event log")
    total, events = log.get("total"), log.get("events")
    if (type(total) is not int or not 0 <= total < 2**63 or not isinstance(events, list) or
            len(events) != min(total, 64) or type(log.get("count")) is not int or log["count"] != len(events)):
        raise ValueError("Expected the complete retained event window")
    selected = []
    for i, event in enumerate(events):
        if (not isinstance(event, dict) or type(event.get("sequence")) is not int or event["sequence"] != total - i or
                event.get("severity") not in ("info", "warning") or not isinstance(event.get("type"), str)):
            raise ValueError("Invalid event or sequence in status")
        if event["severity"] == "warning" or event["type"] in RECOVERIES:
            kind = event["type"]
            item = dict(sequence=event["sequence"], severity=event["severity"],
                        type=kind if kind in KNOWN_WARNINGS or kind in RECOVERIES else "UNKNOWN_EVENT")
            if "device" in event:
                if event["device"] not in DEVICES:
                    raise ValueError("Invalid event device")
                item["device"] = event["device"]
            for key, low, high in (("priority", 1, 6), ("uptime_ms", 0, 2**32-1), ("epoch_s", 0, 2**32-1)):
                if key not in event:
                    continue
                value = event[key]
                if not (key == "epoch_s" and value is None) and (type(value) is not int or not low <= value <= high):
                    raise ValueError("Invalid event priority or time")
                item[key] = value
            selected.append(item)
    return boot, total, list(reversed(selected))


def endpoint(url):
    message = "Provide a valid HTTP(S) webhook URL without whitespace, userinfo or fragment"
    if not isinstance(url, str) or any(char.isspace() or ord(char) < 32 for char in url):
        raise ValueError(message)
    try:
        parts = urlsplit(url)
        port = parts.port
    except ValueError:
        raise ValueError(message) from None
    if (parts.scheme not in ("http", "https") or not parts.hostname or port == 0 or parts.username is not None or
            parts.password is not None or parts.fragment):
        raise ValueError(message)
    return parts


def post(url, body):
    parts = endpoint(url)
    connection = HTTPSConnection if parts.scheme == "https" else HTTPConnection
    with closing(connection(parts.hostname, parts.port, timeout=5)) as conn:
        path = (parts.path or "/") + ("?" + parts.query if parts.query else "")
        conn.request("POST", path, body, {"Content-Type": "application/json",
                                          "Idempotency-Key": hashlib.sha256(body).hexdigest()})
        with conn.getresponse() as reply:
            return 200 <= reply.status < 300


def poll(db, origin, cube, url, now=time.time, *, device=None, warnings_only=False):
    validate_ids([cube])
    endpoint(url)
    if device is not None and device not in DEVICES:
        raise ValueError("Unknown Founder event device")
    subscription = json.dumps([url, device, warnings_only], separators=(",", ":"))
    target = hashlib.sha256(subscription.encode()).hexdigest()
    # Commit the retry reservation before HTTP. A crash can repeat the same key after cooldown.
    with db:
        db.execute("BEGIN IMMEDIATE")
        app_id = db.execute("PRAGMA application_id").fetchone()[0]
        if app_id != STATE_DB_ID:
            if app_id or db.execute("SELECT 1 FROM sqlite_master LIMIT 1").fetchone():
                raise ValueError("Expected a Founder event webhook state file")
            db.execute(f"PRAGMA application_id={STATE_DB_ID}")
            db.execute("CREATE TABLE cursor (boot TEXT PRIMARY KEY, sequence INTEGER NOT NULL)")
            db.execute("""CREATE TABLE delivery (
                id INTEGER PRIMARY KEY CHECK(id=1), cube TEXT, target TEXT, due INTEGER, attempts INTEGER, body BLOB)""")
        first = db.execute("INSERT OR IGNORE INTO delivery VALUES (1,?,?,0,0,NULL)", (cube, target)).rowcount
        stored_cube, stored_target, due, attempts, body = db.execute(
            "SELECT cube,target,due,attempts,body FROM delivery").fetchone()
        if (stored_cube, stored_target) != (cube, target):
            raise ValueError("State belongs to a different controller, webhook or filter")
        if now() < due:
            return "cooldown"
        if body is not None and attempts >= MAX_ATTEMPTS:
            db.execute("UPDATE delivery SET attempts=0,body=NULL")
            return "unacknowledged"
        if body is None:
            boot, total, events = snapshot(get_status(origin), cube)
            row = db.execute("SELECT sequence FROM cursor WHERE boot=?", (boot,)).fetchone()
            previous = row[0] if row else 0
            if previous > total:
                return "older_snapshot"
            db.execute("INSERT OR REPLACE INTO cursor VALUES (?,?)", (boot, total))
            if first:
                return "baseline"
            events = [event for event in events if event["sequence"] > previous and
                      (device is None or event.get("device") == device) and
                      (not warnings_only or event["severity"] == "warning")]
            missing = max(0, total - 64 - previous)
            if not events and not missing:
                return "no_events"
            body = json.dumps(dict(cube_id=cube, boot_session_id=boot, through_sequence=total,
                                   omitted_sequences=missing, events=events), separators=(",", ":")).encode()
            attempts = 0
        attempts += 1
        reserved_at = math.ceil(now())
        retry_at = reserved_at + COOLDOWN_S * 2**(attempts - 1)
        db.execute("UPDATE delivery SET due=?,attempts=?,body=?", (retry_at, attempts, body))
    try:
        acknowledged = post(url, body)
    except (HTTPException, OSError):
        acknowledged = False
    if acknowledged:
        with db:
            # Only failed or uncertain attempts need exponential backoff.
            # A late reply must not change a newer reservation.
            db.execute("UPDATE delivery SET due=?,attempts=0,body=NULL WHERE body=? AND attempts=? AND due=?",
                       (reserved_at + COOLDOWN_S, body, attempts, retry_at))
        return "acknowledged"
    return "delivery_failed"


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("origin", help="HTTP origin of the read-only status endpoint")
    parser.add_argument("cube_id")
    parser.add_argument("state", type=Path, help="Persistent local SQLite file for this subscription")
    parser.add_argument("--device", choices=DEVICES, help="Only events attributed to this equipment or fan port")
    parser.add_argument("--warnings-only", action="store_true", help="Omit recovery events")
    args = parser.parse_args()
    try:
        url = os.environ.get("GROVA_EVENT_WEBHOOK")
        if not url:
            raise ValueError("Set GROVA_EVENT_WEBHOOK to the intended receiver URL")
        with closing(sqlite3.connect(args.state, timeout=10)) as db:
            result = poll(db, args.origin, args.cube_id, url, device=args.device, warnings_only=args.warnings_only)
    except (HTTPException, OSError, sqlite3.Error, ValueError) as exc:
        parser.exit(2, f"{exc}\n")
    print(result)
    return int(result in ("delivery_failed", "unacknowledged"))


if __name__ == "__main__":
    raise SystemExit(main())
