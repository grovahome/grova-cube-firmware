"""Print a Mosquitto ACL for the specified Founder controller IDs."""

import argparse
import re


def render_acl(controller_ids):
    if not controller_ids or any(not re.fullmatch(r"grova-core-[0-9A-F]{12}", cube)
                                 for cube in controller_ids):
        raise ValueError("Expected a Founder controller ID with a 12-digit uppercase MAC suffix")
    if len(set(controller_ids)) != len(controller_ids):
        raise ValueError("Duplicate controller ID")
    blocks = []
    for cube in controller_ids:
        base = f"grova/v1/cubes/{cube}"
        state = [f"{base}/{channel}" for channel in ("availability", "telemetry", "virtual-signals", "ack")]
        command = f"{base}/command"
        blocks.append([f"user {cube}", f"topic read {command}", *[f"topic write {topic}" for topic in state]])
        blocks.append([f"user operator-{cube}", f"topic write {command}", *[f"topic read {topic}" for topic in state]])
        blocks.append([f"user observer-{cube}", *[f"topic read {topic}" for topic in state]])
    return "\n\n".join("\n".join(block) for block in blocks) + "\n"


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("controller", nargs="+", help="Exact cube_id from Founder status")
    try:
        print(render_acl(parser.parse_args().controller), end="")
    except ValueError as error:
        parser.error(str(error))
