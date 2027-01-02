"""Prepare one paired Founder MQTT command offline. This tool never connects to a broker."""

import argparse
from contextlib import closing
from getpass import getpass
import os
from pathlib import Path
import sqlite3

from cryptography.exceptions import UnsupportedAlgorithm
from cryptography.hazmat.primitives import serialization
from cryptography.hazmat.primitives.asymmetric.ed25519 import Ed25519PrivateKey, Ed25519PublicKey

from compare_actuation_history import CUBE_ID
from ota_artifact import new_artifact
from record_soak import BOOT_SESSION_HEX, UINT32_MAX, parse_controller_json


MAX_FRAME = 4096
MQTT_COMMANDS = ("set_rest_mode", "stop_all", "set_device", "run_device", "stop_device", "set_fan_manual",
                 "set_targets", "set_rtc_config", "set_display_config")


def public_hex(key):
    """Return the raw 32-byte verification key as hex for the local USB console."""
    if isinstance(key, Ed25519PrivateKey):
        key = key.public_key()
    if not isinstance(key, Ed25519PublicKey):
        raise ValueError("Expected a dedicated Ed25519 MQTT key")
    return key.public_bytes(serialization.Encoding.Raw, serialization.PublicFormat.Raw).hex()


def check_strings(value, depth=0):
    # Reject isolated surrogate escapes, NUL and excessive ArduinoJson nesting.
    if isinstance(value, str):
        if "\0" in value:
            raise ValueError("NUL in command text")
        value.encode("utf-8")
    elif isinstance(value, (list, dict)):
        if depth >= 10:
            raise ValueError("Command nesting exceeds the firmware limit")
        if isinstance(value, dict):
            for name in value:
                check_strings(name)
            value = value.values()
        for item in value:
            check_strings(item, depth + 1)


def sign_command(key, board_id, boot_session_id, slot, counter, body):
    """Sign exact UTF-8 bytes. API callers must allocate increasing counters per Core, boot and slot."""
    if not isinstance(key, Ed25519PrivateKey):
        raise ValueError("Expected a dedicated Ed25519 MQTT private key")
    if (not isinstance(board_id, str) or not CUBE_ID.fullmatch(board_id)
            or not isinstance(boot_session_id, str) or not BOOT_SESSION_HEX.fullmatch(boot_session_id)
            or type(slot) is not int or not 1 <= slot <= 8
            or type(counter) is not int or not 1 <= counter <= UINT32_MAX):
        raise ValueError("Expected a Founder ID, current boot, slot 1–8 and positive 32-bit counter")
    context = f"GROVA-MQTT-V1 {board_id} {boot_session_id} {slot} {counter:08x}\n".encode("ascii")
    if not isinstance(body, bytes) or len(body) + len(context) + 129 > MAX_FRAME:
        raise ValueError("Expected command bytes fitting a 4096-byte signed frame")
    command = parse_controller_json(body.decode("utf-8"))
    check_strings(command)
    if not isinstance(command, dict) or command.get("cmd") not in MQTT_COMMANDS:
        raise ValueError("Expected a paired MQTT command object")
    if command.get("boot_session_id") != boot_session_id:
        raise ValueError("Command must specify the selected boot_session_id")
    name = command.get("cmd_id")
    if (not isinstance(name, str) or not name.strip() or len(name.encode("utf-8")) > 47
            or any(ord(char) < 32 or ord(char) == 127 for char in name)):
        raise ValueError("Expected a nonblank cmd_id of up to 47 UTF-8 bytes without control characters")
    deadline = command.get("expires_at_s")
    if type(deadline) is not int or not 1 <= deadline <= UINT32_MAX:
        raise ValueError("Expected a positive 32-bit expires_at_s in UTC epoch seconds")
    message = context + body
    return key.sign(message).hex().encode("ascii") + b"\n" + message


def reserve_counter(path, board_id, boot, slot, counter):
    # Commit before publishing. Competing senders sharing the file cannot
    # issue the same number. A failed publication can safely leave a gap.
    with closing(sqlite3.connect(path.resolve())) as db, db:
        db.execute("""CREATE TABLE IF NOT EXISTS counters (
                   board TEXT, boot TEXT, slot INTEGER, number INTEGER,
                   PRIMARY KEY(board, boot, slot))""")
        updated = db.execute("""INSERT INTO counters VALUES (?, ?, ?, ?)
                             ON CONFLICT(board, boot, slot) DO UPDATE SET number = excluded.number
                             WHERE excluded.number > counters.number""", (board_id, boot, slot, counter))
        if updated.rowcount != 1:
            raise ValueError("Counter must increase for this Core, boot and slot")


def main():
    parser = argparse.ArgumentParser(description=__doc__,
                                     epilog="Requires cryptography[ssh]. Use a dedicated Ed25519 key per sender.")
    modes = parser.add_subparsers(dest="mode", required=True)
    public = modes.add_parser("public", help="Print the raw verification key for USB pairing")
    public.add_argument("--key", required=True, type=Path, help="Dedicated OpenSSH Ed25519 public key (.pub)")
    sign = modes.add_parser("sign", help="Write a signed frame to a new file without publishing")
    sign.add_argument("command", type=Path, help="Exact UTF-8 JSON with cmd, cmd_id, boot_session_id and expires_at_s")
    sign.add_argument("--key", required=True, type=Path, help="Dedicated local OpenSSH Ed25519 MQTT private key")
    sign.add_argument("--ask-passphrase", action="store_true", help="Prompt for an encrypted private key")
    sign.add_argument("--board-id", required=True, help="Exact cube_id from controller status")
    sign.add_argument("--boot-session-id", required=True, help="Current boot_session_id (16 lowercase hex digits)")
    sign.add_argument("--slot", required=True, type=int, help="Paired MQTT slot, 1 through 8")
    sign.add_argument("--counter", required=True, type=int, help="Increasing decimal counter from 1 to 4294967295")
    sign.add_argument("--state", type=Path, help="Shared counter database (default KEY.counters.sqlite3)")
    sign.add_argument("--output", required=True, type=Path, help="New binary frame file, transmit exactly as written")
    args = parser.parse_args()
    try:
        with args.key.open("rb") as stream:
            raw = stream.read(8193)
        if len(raw) > 8192:
            raise ValueError("Expected a single dedicated OpenSSH key")
        if args.mode == "public":
            if len(raw.strip().splitlines()) != 1 or not raw.startswith(b"ssh-ed25519 "):
                raise ValueError("Expected one public Ed25519 key")
            print(public_hex(serialization.load_ssh_public_key(raw)))
            return
        password = getpass("MQTT private key passphrase: ").encode() if args.ask_passphrase else None
        try:
            key = serialization.load_ssh_private_key(raw, password)
        except UnsupportedAlgorithm as error:
            raise ValueError("Check the Ed25519 key format and install cryptography[ssh] for encrypted keys.") from error
        except (ValueError, TypeError) as error:
            raise ValueError("Cannot load this OpenSSH private key. Use --ask-passphrase if encrypted.") from error
        with args.command.open("rb") as source:
            body = source.read(MAX_FRAME + 1)
        signed = sign_command(key, args.board_id, args.boot_session_id, args.slot, args.counter, body)
        state = args.state or args.key.with_name(args.key.name + ".counters.sqlite3")
        if args.output.exists() or args.output.is_symlink() or args.output.resolve() == state.resolve():
            raise ValueError("Choose a new output file separate from the counter database")
        with new_artifact(args.output, "grova-mqtt-") as stream:
            if hasattr(os, "fchmod"):
                os.fchmod(stream.fileno(), 0o600)
            stream.write(signed)
            reserve_counter(state, args.board_id, args.boot_session_id, args.slot, args.counter)
    except (OSError, ValueError, TypeError, UnsupportedAlgorithm, sqlite3.Error, EOFError) as error:
        parser.error(str(error))


if __name__ == "__main__":
    main()
