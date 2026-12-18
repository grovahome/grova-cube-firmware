"""Evaluate a bounded virtual-signal recipe against a saved Founder history."""

import argparse
import json
import operator
from pathlib import Path
import re
from statistics import median, pstdev

from compare_actuation_history import MAX_SAMPLE_VALUE, check_capture_identity, parse_history, read_history
from record_soak import parse_controller_json


TRAILING = {"median_samples": median, "stddev_samples": pstdev, "min_samples": min, "max_samples": max,
            "mean_samples": lambda values: sum(values) / len(values)}

MAX_BYTES = 8192
MAX_NODES = 32
MAX_DEPTH = 8
MAX_DEFINITIONS = 8
UNITS = {"C", "K", "%", "pp", "lx", "ppm", "hPa", "kPa", "g/m³", "g/kg", "1"}
OPERATORS = {"min": min, "max": max, "mean": lambda a, b: (a + b) / 2,
             "difference": operator.sub, "ratio": operator.truediv, "scale": operator.mul}


def unit_for(op, left, right):
    if op == "scale":
        if right != "1" or left == "C":
            raise ValueError("Scale requires a dimensionless factor and a non-Celsius input")
        return left
    if left != right:
        raise ValueError(f"{op} requires matching units, received {left} and {right}")
    if op == "ratio":
        if left == "C":
            raise ValueError("A ratio of Celsius temperatures is undefined")
        return "1"
    if op == "difference" and left == "C":
        return "K"
    return left


def evaluate(recipe, history):
    ticks, timeline, series = parse_history(history)
    if (not isinstance(recipe, dict) or recipe.keys() != {"schema", "definitions", "result"} or
            type(recipe["schema"]) is not int or recipe["schema"] not in (1, 2, 3)):
        raise ValueError("Expected a schema-1, schema-2 or schema-3 virtual-signal recipe")
    definitions = recipe["definitions"]
    if (not isinstance(definitions, dict) or not 1 <= len(definitions) <= MAX_DEFINITIONS or
            any(not isinstance(k, str) or not re.fullmatch(r"[a-z][a-z0-9_]{0,31}", k) for k in definitions)):
        raise ValueError("Supply one to eight named definitions using lowercase identifiers")
    result = recipe["result"]
    if not isinstance(result, str) or result not in definitions:
        raise ValueError("Unknown result definition")

    nodes = 0
    active = set()
    cache = {}

    def resolve(name):
        if not isinstance(name, str) or name not in definitions or name in active:
            raise ValueError("Unknown or cyclic virtual-signal reference")
        if name not in cache:
            active.add(name)
            cache[name] = visit(definitions[name], 1)
            active.remove(name)
        return cache[name]

    def visit(node, depth):
        nonlocal nodes
        nodes += 1
        if nodes > MAX_NODES or depth > MAX_DEPTH or not isinstance(node, dict):
            raise ValueError("Expression exceeds node or depth limit, or contains a malformed node")
        keys = node.keys()
        if keys == {"ref"}:
            unit, values, height = resolve(node["ref"])
            height += 1
        elif {"source", "signal"} <= keys:
            if not all(isinstance(node[key], str) for key in ("source", "signal")):
                raise ValueError("Expected a source and signal identifier")
            row = series.get((node["source"], node["signal"]))
            if row is None or row["unit"] not in UNITS:
                raise ValueError("Series is absent or its unit is unsupported")
            fields = keys - {"source", "signal"}
            if not fields:
                return row["unit"], row["values"], 1
            if len(fields) != 1:
                raise ValueError("Expected one trailing statistic per series operand")
            field = fields.pop()
            if field not in TRAILING or recipe["schema"] < (2 if field == "median_samples" else 3):
                raise ValueError("Unsupported trailing statistic for recipe version")
            width = node[field]
            if type(width) is not int or width not in (3, 5):
                raise ValueError("A trailing statistic requires three or five samples")
            values = [None] * len(ticks)
            for end in range(width, len(ticks) + 1):
                start = end - width
                window = row["values"][start:end]
                if None not in window and all(timeline[i] - timeline[i - 1] <= 45000 for i in range(start + 1, end)):
                    values[end - 1] = TRAILING[field](window)
            unit = "K" if field == "stddev_samples" and row["unit"] == "C" else row["unit"]
            return unit, values, 1
        elif keys == {"value", "unit"}:
            value, unit = node["value"], node["unit"]
            if (not isinstance(unit, str) or unit not in UNITS or type(value) not in (int, float) or
                    not -MAX_SAMPLE_VALUE <= value <= MAX_SAMPLE_VALUE):
                raise ValueError("Invalid typed constant")
            return unit, [value] * len(ticks), 1
        elif keys == {"op", "args"}:
            op, args = node["op"], node["args"]
            if not isinstance(op, str) or op not in OPERATORS or not isinstance(args, list) or len(args) != 2:
                raise ValueError("Expected a fixed binary operator and two arguments")
            left, a, lh = visit(args[0], depth + 1)
            right, b, rh = visit(args[1], depth + 1)
            unit = unit_for(op, left, right)
            height = 1 + max(lh, rh)
            values = []
            for tick, x, y in zip(ticks, a, b):
                if x is None or y is None:
                    values.append(None)
                    continue
                if op == "ratio" and y == 0:
                    raise ValueError(f"Division by zero at uptime {tick}")
                value = OPERATORS[op](x, y)
                if not -MAX_SAMPLE_VALUE <= value <= MAX_SAMPLE_VALUE:
                    raise ValueError(f"Result exceeds numeric bounds at uptime {tick}")
                values.append(value)
        else:
            raise ValueError("Malformed virtual-signal node")
        if depth + height - 1 > MAX_DEPTH:
            raise ValueError("Expanded expression exceeds depth limit")
        return unit, values, height

    for name in definitions:
        resolve(name)
    unit, values, _ = cache[result]
    return {"schema": 1, "capture": check_capture_identity(history), "signal": result,
            "unit": unit, "uptimes_ms": ticks, "values": values}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("recipe", type=Path)
    parser.add_argument("history", type=Path)
    args = parser.parse_args()
    try:
        with args.recipe.open("rb") as stream:
            raw = stream.read(MAX_BYTES + 1)
        if len(raw) > MAX_BYTES:
            raise ValueError("Recipe exceeds 8 KiB")
        recipe = parse_controller_json(raw.decode("utf-8"))
        print(json.dumps(evaluate(recipe, read_history(args.history)), allow_nan=False))
    except (OSError, ValueError) as error:
        parser.exit(1, f"{error}\n")


if __name__ == "__main__":
    main()
