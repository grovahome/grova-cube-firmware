"""Explore the local catalogue or prepare a fixed-duration, single-value Founder I²C driver."""

import argparse
from difflib import unified_diff
from pathlib import Path
import re

from founder_sensor_contract import PHYSICAL_SIGNALS, SENSOR_BOUNDS
from generate_physical_signals import identifier
from sensor_inventory import ADDRESSES, SIGNAL_MODELS

ROOT = Path(__file__).resolve().parents[1]
CATALOG = Path("src/controller/sensor_catalog.h")
INVENTORY = Path("tools/sensor_inventory.py")
TEST_DRIVERS = Path("tests/controller/extension/controller")
RESERVED = {0x70: "I²C multiplexer", 0x51: "RTC", 0x3C: "OLED", 0x3D: "OLED"}


def catalogue_lines(query):
    """Match all terms on the same model, address and measurement."""
    words = query.casefold().replace("₂", "2").replace("°c", "c").split()
    units = {spec.unit.casefold() for spec in PHYSICAL_SIGNALS.values()}

    def matches(signal, unit, label="", address=None):
        for word in words:
            if word.startswith("0x"):
                if address is None or word not in (hex(address), f"0x{address:02x}"):
                    return False
            elif word in units:  # The unit C must not match every climate.* signal.
                if word != unit.casefold():
                    return False
            elif word not in signal and word not in label.casefold():
                return False
        return True

    for signal, (unit, models) in SIGNAL_MODELS.items():
        drivers = []
        for model in models:
            label = "SHT4x (SHT41)" if model == "SHT4x" else model
            addresses = [f"0x{address:02X}" for address in ADDRESSES[model]
                         if matches(signal, unit, label, address)]
            if addresses:
                bounds = SENSOR_BOUNDS.get(model)
                limit = f" ({bounds[1]}..{bounds[2]} {unit})" if bounds and bounds[0] == signal else ""
                drivers.append(f"  {label}  {', '.join(addresses)}{limit}")
        if drivers or (not models and matches(signal, unit)):
            spec = PHYSICAL_SIGNALS[signal]
            yield f"{signal}  (MQTT {spec.minimum}..{spec.maximum} {unit})"
            yield from drivers


def parse_address(value):
    try:
        return int(value, 10 if value.isdecimal() else 0)
    except ValueError:
        raise argparse.ArgumentTypeError("Use a decimal or hexadecimal I²C address, e.g. 35 or 0x23") from None


def driver_path(model):
    return CATALOG.parent / f"{model.lower()}_sensor.h"


def driver_headers(root=ROOT):
    # A host profile can override a real header via include path precedence.
    for directory in (CATALOG.parent, TEST_DRIVERS):
        if (root / directory).is_dir():
            for path in (root / directory).iterdir():
                if path.name.lower().endswith("_sensor.h"):
                    yield path.relative_to(root)


def validate_model(model, root=ROOT):
    if not re.fullmatch(r"[A-Za-z][A-Za-z0-9]{0,27}", model):
        raise ValueError("Use 1–28 ASCII letters and digits starting with a letter")
    for name, addresses in ADDRESSES.items():
        if model.lower() == name.lower():
            ports = ", ".join(f"0x{a:02X}" for a in addresses)
            raise ValueError(f"Model {name} is already registered at {ports}")
    header = driver_path(model)
    for path in driver_headers(root):
        if path.name.lower() == header.name:
            raise ValueError(f"{path} already exists. Choose a different model name")


def validate_address(address):
    # Mirror catalog::sensorAddress for early feedback. The C++ catalogue
    # checks every assignment again, including explicitly registered drivers.
    if type(address) is not int or not 0x08 <= address < 0x78:
        raise ValueError("Choose a 7-bit sensor address from 0x08 to 0x77")
    if address in RESERVED:
        raise ValueError(f"0x{address:02X} is reserved for the {RESERVED[address]}")
    owners = [name for name, addresses in ADDRESSES.items() if address in addresses]
    if owners:
        raise ValueError(f"0x{address:02X} is already used by {', '.join(owners)}. "
                         "A shared address needs a joint probe")


def validate_signal(signal):
    if signal not in PHYSICAL_SIGNALS:
        raise ValueError("Choose a registered physical signal")


def validate_conversion(conversion_ms):
    if type(conversion_ms) is not int or not 0 <= conversion_ms < 10000:
        raise ValueError("Conversion time must fit the 10 s freshness window (0–9999 ms)")


def validate(model, address, signal, conversion_ms, root=ROOT):
    validate_model(model, root)
    validate_address(address)
    validate_signal(signal)
    validate_conversion(conversion_ms)


def wizard():
    def ask(prompt, check, parse=str):
        while True:
            answer = input(prompt).strip()
            if answer.casefold() == "/cancel":
                raise EOFError
            try:
                value = parse(answer)
                check(value)
                return value
            except (ValueError, argparse.ArgumentTypeError) as error:
                print(error)

    print("Single-value I²C driver. Use the chip datasheet. Enter /cancel at any prompt to stop.")
    model = ask("1/4 New model name (e.g. RoomLux) > ", validate_model)
    address = ask("2/4 7-bit I²C address (e.g. 0x23 or 35) > ", validate_address, parse_address)
    choices = {str(i): name for i, name in enumerate(PHYSICAL_SIGNALS, 1)}
    for number, name in choices.items():
        print(f"  {number}. {name} ({PHYSICAL_SIGNALS[name].unit})")
    signal = ask("3/4 Measurement number or ID > ", validate_signal, lambda s: choices.get(s, s))
    duration = ask("4/4 Maximum conversion time in ms (0–9999) > ", validate_conversion,
                   lambda s: int(s) if s.isdecimal() else None)
    return model, address, signal, duration


def driver_header(model, signal, unit):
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
    // Check length, status, integrity and range. Assign {signal} in {unit}.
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
    validate(model, address, signal, conversion_ms, root)
    return render_patch(model, f"0x{address:02X}", signal, conversion_ms, identifier(signal),
                        PHYSICAL_SIGNALS[signal].unit, root)


def render_patch(model, address, signal, conversion_ms, symbol, unit, root=ROOT):
    """Format validated CLI fields or placeholders for the embedded dashboard."""
    header = driver_path(model)
    catalog = (root / CATALOG).read_text(encoding="utf-8")
    inventory = (root / INVENTORY).read_text(encoding="utf-8")
    anchor = '#include "controller/single_sensor.h"'
    if catalog.count(anchor) != 1:
        raise ValueError("Review the changed sensor catalogue includes")
    updated = catalog.replace(anchor, anchor + f'\n#include "controller/{header.name}"')
    driver = f"SingleConversionSensor<{model}Protocol, {address}, {conversion_ms}>"
    updated = append_entry(updated, "constexpr Candidate Candidates[] = {", "};",
                           f'single<{driver}>("{model}", {symbol})')
    models = append_entry(inventory, "\nMODELS = {", "\n}", f'"{model}": (({address},), ("{signal}",)),')
    patch = []
    for path, before, after in ((header, "", driver_header(model, signal, unit)),
                                (CATALOG, catalog, updated), (INVENTORY, inventory, models)):
        name = path.as_posix()
        patch.extend(unified_diff(before.splitlines(True), after.splitlines(True),
                                  f"a/{name}" if before else "/dev/null", f"b/{name}"))
    return "".join(patch)


def main():
    parser = argparse.ArgumentParser(description=__doc__, allow_abbrev=False,
                                     usage="%(prog)s --list [FILTER]\n"
                                           "       %(prog)s --wizard [--check | --output FILE]\n"
                                           "       %(prog)s model address signal --conversion-ms MS (--check | --output FILE)")
    parser.add_argument("model", nargs="?", help="New model name, e.g. RoomLux")
    parser.add_argument("address", nargs="?", type=parse_address, help="Free 7-bit I²C address, e.g. 0x23")
    parser.add_argument("signal", nargs="?", choices=PHYSICAL_SIGNALS)
    parser.add_argument("--conversion-ms", type=int, metavar="MS", help="Maximum conversion time in ms")
    parser.add_argument("--wizard", action="store_true", help="Guided check. Use --output to create a patch")
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument("--list", nargs="?", const="", metavar="FILTER",
                      help="Show signals, units and drivers. Filter by model, signal, unit or 0x address")
    mode.add_argument("--check", action="store_true", help="Check the proposal offline without writing a patch")
    mode.add_argument("--output", type=Path, help="New patch file to create")
    args = parser.parse_args()
    proposal = (args.model, args.address, args.signal, args.conversion_ms)
    if args.wizard and (args.list is not None or any(value is not None for value in proposal)):
        parser.error("--wizard accepts only --check or --output FILE")
    if args.list is not None:
        if any(value is not None for value in proposal):
            parser.error("--list accepts only an optional filter")
        print("Local catalogue. No bus scan. Ranges show software input limits.")
        lines = list(catalogue_lines(args.list))
        print("\n".join(lines) or "No matches. Run with --list to see all signals and drivers.")
        return
    if not args.wizard:
        if not args.check and args.output is None:
            parser.error("Choose --list, --wizard, --check or --output FILE")
        if None in proposal:
            parser.error("--check and --output require model, address, signal and --conversion-ms")
    try:
        model, address, signal, duration = wizard() if args.wizard else proposal
        patch = sensor_patch(model, address, signal, duration)
        if args.output is None:
            print(f"{model} at 0x{address:02X} is available in the local catalogue. No bus scan.")
            print(f"{signal} ({PHYSICAL_SIGNALS[signal].unit}), {duration} ms")
            print(f"Source on port 0 would be {model}@ch0/0x{address:02X}")
            print(f"The proposed driver would use {driver_path(model)}")
            if args.wizard:
                print("No files written. To create the patch, run")
                print(f"python tools/new_sensor.py {model} 0x{address:02X} {signal} "
                      f"--conversion-ms {duration} --output {model.lower()}.patch")
            return
        with args.output.open("x", encoding="utf-8", newline="\n") as output:
            output.write(patch)
    except (EOFError, KeyboardInterrupt):
        parser.exit(1, "\nCancelled.\n")
    except (OSError, ValueError) as error:
        parser.error(str(error))
    print(f"Created {args.output}. Review with git apply --stat, then apply with git apply.")
    print("After applying it, refresh the dashboard template with python tools/generate_driver_kit.py")
    print(f"Implement identify, start and read in {driver_path(model)} before testing.")


if __name__ == "__main__":
    main()
