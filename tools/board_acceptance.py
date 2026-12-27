"""List open Founder acceptances and local bench evidence by commissioned board."""

import argparse
import json
from pathlib import Path

from audit_board2_soak import BOARD as WORKLOAD_BOARD, LONG_STAGES
from check_founder_bench import ARCHIVE_ERRORS, STAGES, check, local
from fan_stall_evidence import read_capture
from founder_matrix import LEDGER, ROADMAP, open_items, parse_matrix
from soak_schema import CUBE_ID


def bench_status(board, folder):
    if folder == "-":
        return {"status": "NOT_SUBMITTED", "unresolved": list(STAGES)}
    try:
        report = check(Path(folder), board, diagnose=True)
    except ARCHIVE_ERRORS as error:
        # A foreign or unreadable archive cannot supply grades for this board.
        return {"status": "INVALID", "error": str(error), "unresolved": list(STAGES)}
    return {"status": "ISSUES" if report["unresolved"] else "REVIEW_NEEDED",
            "firmware_version": report["firmware_version"], "plan_sha256": report["plan_sha256"],
            "unresolved": report["unresolved"],
            "stages": {name: row["verdict"] for name, row in report["stages"].items()}}


def overview(boards, assignments, items):
    """Keep global open items distinct from the user-supplied allocation of work."""
    selected = {}
    seen = set()
    for board, folder in boards:
        if not CUBE_ID.fullmatch(board) or board.lower() in seen:
            raise ValueError("Select each Founder board once")
        selected[board] = folder
        seen.add(board.lower())
    if not selected or assignments.keys() - selected.keys():
        raise ValueError("Select the exact board IDs used in the assignments")

    pending = {}
    for board, folder in selected.items():
        keys = assignments.get(board, [])
        if (not isinstance(keys, list) or not all(isinstance(key, str) and key in items for key in keys)
                or len(set(keys)) != len(keys)):
            raise ValueError(f"Expected a list of unique open item IDs for {board}")
        planned = set(keys)
        if folder != "-" and "TEST-004" in items:
            planned.add("TEST-004")
        if board == WORKLOAD_BOARD and "PERF-003" in items:
            planned.add("PERF-003")
        elif "PERF-003" in planned:
            raise ValueError("The Action workloads require Board 2")
        pending[board] = sorted(planned, key=lambda key: (items[key]["priority"], key))

    views = {}
    for board, folder in selected.items():
        view = {"open": pending[board], "bench": bench_status(board, folder)}
        if "PERF-003" in pending[board]:
            view["workload_stages"] = list(LONG_STAGES)
        views[board] = view
    unassigned = sorted(items.keys() - set().union(*pending.values()))
    return {"scope": "local_founder_acceptance_planning", "physical_acceptance": "OPEN",
            "open_count": len(items), "boards": views, "unassigned": unassigned, "items": items}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--board", nargs=2, action="append", required=True, metavar=("ID", "ARCHIVE"),
                        help="Repeat per board. Use - for a board without a submitted dossier.")
    parser.add_argument("--assignments", type=Path, help="Local JSON object mapping board IDs to lists of open item IDs")
    args = parser.parse_args()
    try:
        tasks = open_items(parse_matrix(ROADMAP.read_text(encoding="utf-8")), LEDGER.read_text(encoding="utf-8"))
        assignments = read_capture(local(args.assignments))[0] if args.assignments else {}
        report = overview(args.board, assignments, tasks)
    except ARCHIVE_ERRORS as error:
        parser.exit(2, f"Invalid acceptance input: {error}\n")
    print(json.dumps(report, indent=2, ensure_ascii=False))
    return 2 if any(view["bench"]["status"] == "INVALID" for view in report["boards"].values()) else 0


if __name__ == "__main__":
    raise SystemExit(main())
