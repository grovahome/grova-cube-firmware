"""Read four HTTPS memory samples on one explicitly selected, isolated paired Core."""

import argparse
import base64
from contextlib import contextmanager
import getpass
import hashlib
import http.client
from ipaddress import IPv4Address
import json
from pathlib import Path
import re
import ssl
import warnings

from compare_actuation_history import CUBE_ID
from record_soak import BOOT_SESSION_HEX, UINT32_MAX, memory_regions, parse_controller_json, uint32_fields


COUNTERS = ("established", "setup_errors", "failed", "timeouts")
FIELDS = (*COUNTERS, "active", "max_active", "max_handshake_ms")
MEMORY_PATH = "/api/v1/diagnostics/memory"


@contextmanager
def connection(context, host, port, board_id, fingerprint):
    client = http.client.HTTPSConnection(host, port, context=context, timeout=6)
    client.auto_open = False  # Never let a request reconnect without checking the new leaf.
    try:
        client.connect()
        peer = client.sock
        names = [name for attributes in peer.getpeercert().get("subject", ())
                 for tag, name in attributes if tag == "commonName"]
        if names != [board_id] or hashlib.sha256(peer.getpeercert(binary_form=True)).hexdigest() != fingerprint:
            raise ValueError("Certificate differs from the USB board identity or fingerprint")
        yield client
    finally:
        client.close()


def snapshot(client, authorization, board_id):
    client.request("GET", MEMORY_PATH, headers={"Authorization": authorization})
    with client.getresponse() as response:
        if response.status != 200:
            raise ValueError(f"Expected administrator access to memory diagnostics, received HTTP {response.status}")
        length = response.getheader("Content-Length", "")
        if (not re.fullmatch(r"[1-9][0-9]{0,3}", length) or int(length) > 1024
                or response.getheader("Transfer-Encoding") is not None
                or response.getheader("Content-Encoding") is not None):
            raise ValueError("Expected a bounded uncompressed memory response")
        raw = response.read(int(length))
        if len(raw) != int(length):
            raise ValueError("Incomplete memory response")
    document = parse_controller_json(raw.decode("utf-8"))
    regions = memory_regions(document)
    tls = document.get("https")
    values = uint32_fields(tls, FIELDS)
    if (len(values) != len(FIELDS) or tls.get("cube_id") != board_id
            or not isinstance(tls.get("boot_session_id"), str)
            or not BOOT_SESSION_HEX.fullmatch(tls["boot_session_id"])
            or not 1 <= values["active"] <= values["max_active"] <= min(2, values["established"])
            or any(values[key] == UINT32_MAX for key in COUNTERS)):
        raise ValueError("Missing or inconsistent HTTPS session measurements")
    stack = tls.get("min_worker_stack_bytes")
    if "min_worker_stack_bytes" not in tls or (stack is not None and (type(stack) is not int or not 0 <= stack <= 16384)):
        raise ValueError("Invalid handshake stack observation")
    return dict(values, boot_session_id=tls["boot_session_id"], min_worker_stack_bytes=stack, **regions)


def measure(host, ca, board_id, fingerprint, user, password, *, port=443):
    address = IPv4Address(host)
    if (address.is_unspecified or address.is_multicast or address.is_reserved
            or not CUBE_ID.fullmatch(board_id) or not re.fullmatch("[0-9a-f]{64}", fingerprint)):
        raise ValueError("Specify the Core IPv4 address, board ID and lowercase USB certificate fingerprint")
    if not re.fullmatch("grova[1-8]", user) or not re.fullmatch("[0-9a-f]{32}", password):
        raise ValueError("Expected a paired USB administrator grant")
    context = ssl.create_default_context(cafile=str(ca))
    context.minimum_version = ssl.TLSVersion.TLSv1_2
    token = base64.b64encode(f"{user}:{password}".encode("ascii")).decode("ascii")

    def connect():
        return connection(context, str(address), port, board_id, fingerprint)

    def read(client):
        return snapshot(client, "Basic " + token, board_id)

    with connect() as single:
        before = read(single)
    with connect() as first:
        with connect() as second:
            both = read(second)
        remaining = read(first)
    with connect() as fresh:
        after = read(fresh)

    rows = (before, both, remaining, after)
    # This verifies simultaneous sessions at the instant of measurement.
    # A previous high-water mark cannot substitute for that observation.
    if (len({row["boot_session_id"] for row in rows}) != 1
            or [row["active"] for row in rows] != [1, 2, 1, 1]
            or [row["established"] - before["established"] for row in rows] != [0, 2, 2, 3]):
        raise ValueError("Expected an isolated single, concurrent, remaining and fresh session in one boot")
    for left, right in zip(rows, rows[1:]):
        if any(left[key] != right[key] for key in ("failed", "timeouts", "setup_errors")):
            raise ValueError("Handshake errors changed during the measurement")
        low, high = left["min_worker_stack_bytes"], right["min_worker_stack_bytes"]
        if (left["max_active"] > right["max_active"] or left["max_handshake_ms"] > right["max_handshake_ms"]
                or (low is None) != (high is None) or (low is not None and low < high)):
            raise ValueError("Inconsistent peak or stack measurements")
    return dict(cube_id=board_id, certificate_sha256=fingerprint, physical_acceptance="OPEN",
                samples=dict(before=before, concurrent=both, remaining=remaining, after=after))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("host", help="Commissioned controller IPv4 address")
    parser.add_argument("--ca", type=Path, required=True, help="Verified public ca.pem")
    parser.add_argument("--board-id", required=True, help="Expected cube_id from USB")
    parser.add_argument("--fingerprint", required=True, help="SHA-256 from the USB access fingerprint command")
    parser.add_argument("--user", required=True, help="Paired administrator, e.g. grova1")
    args = parser.parse_args()
    try:
        with warnings.catch_warnings():
            warnings.simplefilter("error", getpass.GetPassWarning)
            password = getpass.getpass("Paired administrator password: ")
        report = measure(**vars(args), password=password)
    except (getpass.GetPassWarning, EOFError):
        parser.exit(2, "Use a terminal with hidden password input\n")
    except (OSError, http.client.HTTPException):
        parser.exit(2, "Verified HTTPS connection or response failed\n")
    except ValueError as error:
        parser.exit(2, f"{error}\n")
    print(json.dumps(report, indent=2))


if __name__ == "__main__":
    main()
