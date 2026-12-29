"""Create a reviewable patch for one fixed-duration, single-value Founder I²C driver."""

import argparse
from difflib import unified_diff
from pathlib import Path
import re

from founder_sensor_contract import PHYSICAL_SIGNALS
from generate_physical_signals import identifier
from sensor_inventory import ADDRESSES

ROOT = Path(__file__).resolve().parents[1]
CATALOG = Path("src/controller/sensor_catalog.h")
INVENTORY = Path("tools/sensor_inventory.py")


def validate(model, address, signal, conversion_ms):
    if not re.fullmatch(r"[A-Za-z][A-Za-z0-9]{0,27}", model):
        raise ValueError("Use 1–28 ASCII letters and digits starting with a letter")
    if any(model.lower() == name.lower() for name in ADDRESSES):
        raise ValueError(f"Model {model} is already registered")
    # Mirror catalog::sensorAddress for early feedback. The C++ catalogue
    # checks every assignment again, including explicitly registered drivers.
    if type(address) is not int or not 0x08 <= address < 0x78 or address in (0x70, 0x51, 0x3C, 0x3D):
        raise ValueError("Reserved I²C address. Use a free 7-bit sensor address")
    for name, addresses in ADDRESSES.items():
        if address in addresses:
            raise ValueError(f"0x{address:02X} is already used by {name}. A shared address needs a joint probe")
    if signal not in PHYSICAL_SIGNALS:
        raise ValueError("Choose a registered physical signal")
    if type(conversion_ms) is not int or not 0 <= conversion_ms < 10000:
        raise ValueError("Conversion time must fit the 10 s freshness window (0–9999 ms)")


def driver_header(model, signal):
    return f'''#pragma once

#include "controller/single_conversion_sensor.h"

namespace founderDevices {{
// Implement these three hooks using the chip datasheet. The Core owns Wire
// and the mux. Never delay, initialise the bus or retain shared port state.
struct {model}Protocol {{
  static bool identify(uint8_t /*address*/) {{
    // Verify the chip ID without changing registers. An ACK alone is insufficient.
    return false;
  }}

  static bool start(uint8_t /*address*/) {{
    // Start one conversion and verify the entire transaction.
    return false;
  }}

  static ConversionReading read(uint8_t /*address*/, float& /*value*/) {{
    // Check length, status, integrity and range. Assign {signal} in {PHYSICAL_SIGNALS[signal].unit}.
    // Use Invalid for rejected results and Failed for bus or identity errors.
    return ConversionReading::Failed;
  }}
}};
}}  // namespace founderDevices
'''


def append_entry(text, start, end, entry):
    if text.count(start) != 1:
        raise ValueError(f"Review the changed catalogue near {start}")
    finish = text.index(end, text.index(start))
    return text[:finish].rstrip().rstrip(",") + ",\n    " + entry + text[finish:]


def sensor_patch(model, address, signal, conversion_ms, root=ROOT):
    validate(model, address, signal, conversion_ms)
    header = Path(f"src/controller/{model.lower()}_sensor.h")
    if (root / header).exists():
        raise ValueError(f"{header} already exists")
    catalog = (root / CATALOG).read_text(encoding="utf-8")
    inventory = (root / INVENTORY).read_text(encoding="utf-8")
    anchor = '#include "controller/single_sensor.h"'
    if catalog.count(anchor) != 1:
        raise ValueError("Review the changed sensor catalogue includes")
    updated = catalog.replace(anchor, anchor + f'\n#include "controller/{header.name}"')
    driver = f"SingleConversionSensor<{model}Protocol, 0x{address:02X}, {conversion_ms}>"
    updated = append_entry(updated, "constexpr Candidate Candidates[] = {", "};",
                           f'single<{driver}>("{model}", {identifier(signal)})')
    models = append_entry(inventory, "\nMODELS = {", "\n}", f'"{model}": ((0x{address:02X},), ("{signal}",)),')
    patch = []
    for path, before, after in ((header, "", driver_header(model, signal)),
                                (CATALOG, catalog, updated), (INVENTORY, inventory, models)):
        name = path.as_posix()
        patch.extend(unified_diff(before.splitlines(True), after.splitlines(True),
                                  f"a/{name}" if before else "/dev/null", f"b/{name}"))
    return "".join(patch)


def main():
    parser = argparse.ArgumentParser(description=__doc__, allow_abbrev=False)
    parser.add_argument("model", help="New model name, e.g. TestLux")
    parser.add_argument("address", type=lambda value: int(value, 0), help="Free 7-bit I²C address, e.g. 0x23")
    parser.add_argument("signal", choices=PHYSICAL_SIGNALS)
    parser.add_argument("--conversion-ms", type=int, required=True, help="Maximum conversion time in ms")
    parser.add_argument("--output", type=Path, required=True, help="New patch file to create")
    args = parser.parse_args()
    try:
        patch = sensor_patch(args.model, args.address, args.signal, args.conversion_ms)
        with args.output.open("x", encoding="utf-8", newline="\n") as output:
            output.write(patch)
    except (OSError, ValueError) as error:
        parser.error(str(error))
    print(f"Created {args.output}. Review with git apply --stat, then apply with git apply.")
    print(f"Implement identify, start and read in src/controller/{args.model.lower()}_sensor.h before testing.")


if __name__ == "__main__":
    main()
