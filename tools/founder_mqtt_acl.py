"""Print a Mosquitto ACL for the specified Founder controller IDs."""

import argparse
from graphlib import CycleError, TopologicalSorter
import re

from founder_sensor_contract import node_input_id


def validate_ids(controller_ids):
    if not controller_ids or any(not re.fullmatch(r"grova-core-[0-9A-F]{12}", cube)
                                 for cube in controller_ids):
        raise ValueError("Expected a Founder controller ID with a 12-digit uppercase MAC suffix")
    if len(set(controller_ids)) != len(controller_ids):
        raise ValueError("Duplicate controller ID")


def render_acl(controller_ids, home_assistant=False, inputs=(), shares=(), nodes=(), automation_shares=(),
               ha_virtual_signals=()):
    validate_ids(controller_ids)
    if ha_virtual_signals:
        validate_ids(ha_virtual_signals)
        if not home_assistant or not set(ha_virtual_signals).issubset(controller_ids):
            raise ValueError("Virtual signal access requires Home Assistant and listed controller IDs")
    blocks = []
    discovery_writer = ["user founder-discovery"]
    discovery_reader = ["user founder-homeassistant"]
    by_cube = {cube: [] for cube in controller_ids}
    sources = {}
    dependencies = TopologicalSorter()
    for source, target, sensor in [*shares, *automation_shares]:
        if source not in by_cube or source == target or (target, sensor) in sources:
            raise ValueError("A shared input needs one distinct source Core")
        sources[target, sensor] = source
        dependencies.add(target, source)
    node_inputs = [(cube, node_input_id(node, signal)) for cube, node, signal in nodes]
    for cube, sensor in [*inputs, *sources, *node_inputs]:
        if (cube not in by_cube or not re.fullmatch(r"[a-z0-9]{1,18}", sensor) or
                sensor in by_cube[cube] or len(by_cube[cube]) >= 4):
            raise ValueError("Choose up to four distinct input IDs per listed controller")
        by_cube[cube].append(sensor)
    if automation_shares:
        try:
            dependencies.prepare()
        except CycleError as error:
            raise ValueError("Cycle in automation sharing plan: " + " -> ".join(error.args[1])) from error
    for cube in controller_ids:
        base = f"grova/v1/cubes/{cube}"
        state = [f"{base}/{channel}" for channel in ("availability", "telemetry", "virtual-signals", "ack")]
        command = f"{base}/command"
        controller = [f"user {cube}", f"topic read {command}", *[f"topic write {topic}" for topic in state]]
        blocks.append(controller)
        descriptors = []
        for sensor in by_cube[cube]:
            topic = f"{base}/input/{sensor}"
            controller.append(f"topic read {topic}")
            if (cube, sensor) in sources:
                source = sources[cube, sensor]
                blocks.append([f"user share-{cube}-{sensor}", f"topic read grova/v1/cubes/{source}/telemetry",
                               f"topic write {topic}"])
            elif (cube, sensor) in node_inputs:
                descriptor = f"{base}/nodes/{sensor}/descriptor"
                descriptors.append(descriptor)
                blocks.append([f"user node-{cube}-{sensor}", f"topic write {topic}", f"topic write {descriptor}"])
            else:
                blocks.append([f"user input-{cube}-{sensor}", f"topic write {topic}"])
        reads = [f"topic read {topic}" for topic in [*state, *descriptors]]
        blocks.append([f"user operator-{cube}", f"topic write {command}", *reads])
        blocks.append([f"user observer-{cube}", *reads])
        if home_assistant:
            discovery = f"homeassistant/device/{cube}/config"
            discovery_writer.append(f"topic write {discovery}")
            for topic in (discovery, *state[:2]):
                discovery_reader.append(f"topic read {topic}")
            if cube in ha_virtual_signals:
                discovery_reader.append(f"topic read {base}/virtual-signals")
    if home_assistant:
        blocks.extend([discovery_writer, discovery_reader])
    return "\n\n".join("\n".join(block) for block in blocks) + "\n"


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("controller", nargs="+", help="Exact cube_id from Founder status")
    parser.add_argument("--home-assistant", action="store_true", help="Include read-only discovery and provisioning accounts")
    parser.add_argument("--ha-virtual-signals", action="append", default=[], metavar="CUBE",
                        help="Also allow Home Assistant to read this Core's virtual-signals snapshot (repeatable)")
    parser.add_argument("--input", nargs=2, action="append", default=[], metavar=("CUBE", "ID"),
                        help="Add a sensor publisher restricted to this Core and input")
    parser.add_argument("--share", nargs=3, action="append", default=[], metavar=("SOURCE", "TARGET", "ID"),
                        help="Authorize one relay from Core telemetry to a distinct Core input")
    parser.add_argument("--node", nargs=3, action="append", default=[], metavar=("CUBE", "NODE", "SIGNAL"),
                        help="Authorize a sensor node's exact descriptor and reading topics")
    parser.add_argument("--automation-share", nargs=3, action="append", default=[], metavar=("SOURCE", "TARGET", "ID"),
                        help="Authorize a shared rule input and check the complete Core sharing plan for cycles")
    args = parser.parse_args()
    try:
        print(render_acl(args.controller, args.home_assistant, args.input, args.share, args.node,
                         args.automation_share, args.ha_virtual_signals), end="")
    except ValueError as error:
        parser.error(str(error))
