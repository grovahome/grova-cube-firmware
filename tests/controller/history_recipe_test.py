"""Regress typed arithmetic, reference validation and the saved-file CLI."""

import json
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

from actuation_history_test import SENSOR, QUANTITY, snapshot, UINT32_MAX

ROOT = Path(__file__).resolve().parents[2]
from evaluate_history_recipe import evaluate, MAX_DEPTH, MAX_NODES


def literal(value, unit="1"):
    return {"value": value, "unit": unit}


def operation(op, a, b):
    return {"op": op, "args": [a, b]}


def recipe(expr, **definitions):
    return {"schema": 1, "definitions": {**definitions, "result": expr}, "result": "result"}


class HistoryRecipeTest(unittest.TestCase):
    def test_trailing_median_respects_gaps_missing_values_and_uptime_wrap(self):
        history = snapshot(UINT32_MAX - 15000)
        history["series"][0]["values"] = [24, 0, 20, 2, 0, None, 4, 0, 3, 2, 7]
        for stamp in history["samples"][9:]:
            stamp["uptime_ms"] += 15001
        leaf = {"source": SENSOR, "signal": QUANTITY, "median_samples": 3}
        result = evaluate({**recipe(leaf), "schema": 2}, history)
        self.assertEqual(result["values"], [None, None, 20, 2, 2, None, None, None, 3, None, None])
        leaf["median_samples"] = 5
        self.assertEqual(evaluate({**recipe(leaf), "schema": 2}, history)["values"], [None]*4 + [2] + [None]*6)
        with self.assertRaises(ValueError):
            evaluate(recipe(leaf), history)

    def test_trailing_statistics_keep_units_and_require_contiguous_finite_values(self):
        history = snapshot(UINT32_MAX - 15000)
        history["series"][0]["values"] = [0, 9, -3, 6, 0, None, 4, 0, 8, 10, 0]
        for stamp in history["samples"][9:]:
            stamp["uptime_ms"] += 15001
        for field, expected in (("min_samples", [-3, -3, -3, 0]),
                                ("max_samples", [9, 9, 6, 8]),
                                ("mean_samples", [2, 4, 1, 4])):
            leaf = {"source": SENSOR, "signal": QUANTITY, field: 3}
            result = evaluate({**recipe(leaf), "schema": 3}, history)
            self.assertEqual(result["unit"], "C")
            self.assertEqual(result["values"], [None, None, *expected[:3], None, None, None, expected[3], None, None])

        leaf = {"source": SENSOR, "signal": QUANTITY, "stddev_samples": 3}
        result = evaluate({**recipe(leaf), "schema": 3}, history)
        self.assertEqual(result["unit"], "K")
        self.assertAlmostEqual(result["values"][2], 26 ** 0.5)
        self.assertIsNone(result["values"][9])

    def test_references_units_gaps_identity_and_wrap(self):
        h = snapshot(UINT32_MAX - 15000)
        h["capture"] = {"cube_id": "grova-core-001122334455", "boot_session_id": "0123456789abcdef"}
        h["series"][0]["values"][:3] = [20, None, 0]
        temp = {"source": SENSOR, "signal": QUANTITY}
        r = recipe(operation("scale", {"ref": "delta"}, literal(2)),
                   delta=operation("difference", temp, literal(10, "C")))
        result = evaluate(r, h)
        self.assertEqual(result["unit"], "K")
        self.assertEqual(result["values"][:3], [20, None, -20])
        self.assertEqual(result["uptimes_ms"][1], 14999)
        self.assertEqual(result["capture"], h["capture"])

    def test_operator_matrix(self):
        h = snapshot()
        for op, left, right, unit, value in (
                ("min", literal(3, "C"), literal(5, "C"), "C", 3),
                ("max", literal(0, "%"), literal(5, "%"), "%", 5),
                ("mean", literal(2, "C"), literal(5, "C"), "C", 3.5),
                ("ratio", literal(5, "lx"), literal(2, "lx"), "1", 2.5),
                ("difference", literal(1, "ppm"), literal(2, "ppm"), "ppm", -1),
                ("scale", literal(1, "hPa"), literal(0), "hPa", 0)):
            with self.subTest(op=op):
                out = evaluate(recipe(operation(op, left, right)), h)
                self.assertEqual((out["unit"], out["values"][0]), (unit, value))
        for expr in (operation("mean", literal(1, "C"), literal(1, "K")),
                     operation("scale", literal(2, "C"), literal(2)),
                     operation("scale", literal(2), literal(2, "ppm")),
                     operation("ratio", literal(2, "C"), literal(1, "C")),
                     operation("ratio", literal(2), literal(0)),
                     operation("scale", literal(2e38), literal(2)),
                     operation("other", literal(1), literal(2)), literal(True), literal(1, "bad"),
                     {"source": SENSOR, "signal": "absent"}, {"ref": []}, {"value": 1, "unit": []}):
            with self.subTest(expr=expr), self.assertRaises(ValueError):
                evaluate(recipe(expr), h)

    def test_cycles_unreachable_nodes_expanded_depth_and_budget(self):
        h = snapshot()
        for bad in (recipe({"ref": "result"}), recipe(literal(1), a={"ref": "b"}, b={"ref": "a"}),
                    recipe({"ref": "absent"}), recipe(literal(2), unused={"op": "other"}),
                    recipe(literal(1), **{f"s{i}": literal(i) for i in range(8)})):
            with self.assertRaises(ValueError):
                evaluate(bad, h)
        tree = literal(1)
        for _ in range(MAX_DEPTH - 2):
            tree = operation("max", tree, literal(1))
        self.assertEqual(evaluate(recipe({"ref": "a"}, a=tree), h)["values"][0], 1)
        with self.assertRaisesRegex(ValueError, "depth"):
            evaluate(recipe({"ref": "b"}, a=tree, b={"ref": "a"}), h)
        tree = literal(1)
        nodes = 1
        while nodes <= MAX_NODES:
            tree = operation("mean", tree, tree)
            nodes = nodes * 2 + 1
        with self.assertRaisesRegex(ValueError, "node"):
            evaluate(recipe(tree), h)

    def test_saved_recipe_cli_and_invalid_json(self):
        with tempfile.TemporaryDirectory() as directory:
            h, r = (Path(directory) / name for name in ("history.json", "recipe.json"))
            h.write_text(json.dumps(snapshot()), encoding="utf-8")
            cmd = [sys.executable, str(ROOT / "tools/evaluate_history_recipe.py"), str(r), str(h)]
            r.write_text(json.dumps(recipe(literal(0))), encoding="utf-8")
            self.assertEqual(json.loads(subprocess.check_output(cmd))["values"], [0] * 11)
            for raw in (b" " * 8193, b'{"schema":1,"schema":1}', b"\xff", b"[]", b"NaN"):
                r.write_bytes(raw)
                result = subprocess.run(cmd, capture_output=True)
                self.assertEqual(result.returncode, 1)
                self.assertFalse(result.stdout)


if __name__ == "__main__":
    unittest.main()
