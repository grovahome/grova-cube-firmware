"""Compare the production history preview route with the independent offline evaluator."""

import json
import math
import subprocess
import sys
from pathlib import Path

from history_recipe_test import literal, operation, recipe
from evaluate_history_recipe import evaluate
from record_soak import parse_controller_json


def main(binary):
    probe = {"source": "climate-probe", "signal": "climate.temperature_c"}
    shared = {"ref": "delta"}
    delta = operation("difference", probe, literal(20, "C"))
    cases = [recipe(probe), recipe(operation("mean", shared, shared), delta=delta),
             recipe(operation("ratio", literal(1), literal(0))),
             recipe(operation("ratio", literal(1, "K"), delta)),
             recipe(operation("min", probe, literal(-1, "C"))),
             recipe(operation("max", probe, literal(0, "C"))),
             recipe(operation("scale", delta, literal(2))),
             recipe(operation("scale", literal(2e38), literal(2))),
             recipe(operation("difference", probe, literal(5, "K"))),
             recipe(operation("ratio", probe, probe)), recipe({"ref": "loop"}, loop={"ref": "loop"}),
             recipe(literal(1), unused={"ref": "unused"}), recipe(literal(True)),
             recipe(literal(1), unused={"ref": "missing"}), recipe({"source": "fake", "signal": "fake"})]
    for unit in ("C", "K", "%", "lx", "ppm", "hPa", "kPa", "g/m³", "1"):
        for op in ("min", "max", "mean", "difference", "ratio", "scale"):
            for right in (unit, "1", "unknown"):
                cases.append(recipe(operation(op, literal(4, unit), literal(2, right))))
    for width in (3, 5, 4, True, "3"):
        leaf = {**probe, "median_samples": width}
        cases.append(recipe(leaf))
        cases.append({**recipe(operation("difference", probe, {"ref": "filtered"}), filtered=leaf), "schema": 2})
    for field in ("min_samples", "max_samples", "mean_samples", "stddev_samples"):
        for schema in (1, 2, 3):
            for width in (3, 5, 4, True):
                leaf = {**probe, field: width}
                cases.append({**recipe({"ref": "window"}, window=leaf), "schema": schema})
    cases.append({**recipe({**probe, "min_samples": 3, "mean_samples": 3}), "schema": 3})
    for invalid in (None, 0, True, [], {}, {"ref": 0}, {"ref": "result\0other"},
                    {"op": "mean", "args": []}, {"value": 2, "unit": "C", "extra": 1}):
        cases.append(recipe(invalid))
    for count in (8, 9):
        definitions = {f"s{i}": literal(i) for i in range(count)}
        cases.append({"schema": 1, "definitions": definitions, "result": "s0"})
    wide = literal(1)
    for _ in range(4):
        wide = operation("max", wide, wide)
    cases.extend([recipe(wide), recipe({"ref": "a"}, a=wide), recipe({"ref": "b"}, a=wide, b={"ref": "a"})])
    deep = literal(1)
    for i in range(8):
        cases.append(recipe(deep))
        deep = operation("mean", deep, literal(i))
    requests = [json.dumps(case, separators=(",", ":")) for case in cases]
    requests.append(requests[0].ljust(8192))
    requests += ['{"schema":1,"schema":1}', '{"op":"\\u0000"}', ' ' * 8193]
    result = subprocess.run([str(binary), "--history-recipe"], input="\n".join(requests) + "\n",
                            text=True, capture_output=True, timeout=60, check=True, encoding="utf-8")
    snapshot, *rows = result.stdout.splitlines()
    history = parse_controller_json(snapshot)
    assert len(rows) == len(requests)
    for raw, row in zip(requests, rows):
        code, body = row.split(" ", 1)
        actual = json.loads(body)
        try:
            if len(raw.encode()) > 8192:
                raise ValueError("size")
            expected = evaluate(parse_controller_json(raw), history)
        except ValueError:
            assert int(code) == (413 if len(raw) > 8192 else 400), (raw, code, actual)
        else:
            wanted = expected.pop("values")
            measured = actual.pop("values", [])
            assert int(code) == 200 and expected == actual and len(measured) == len(wanted), (raw, code, actual)
            for a, b in zip(measured, wanted):
                if a is None or b is None:
                    assert a is b, (raw, a, b)
                else:
                    assert math.isclose(a, b, rel_tol=1e-6, abs_tol=1e-9), (raw, a, b)
    print(f"Founder history recipe API and offline evaluator agree on {len(rows)} requests")


if __name__ == "__main__":
    main(Path(sys.argv[1]))
