"""Check opening and watering evidence against the Founder live-history schema."""

import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "tools"))
from analyze_history_patterns import compare_observations, opening_patterns, watering_patterns
from cycle_journal import finish, initialize, observe
from record_soak import FOUNDER_OUTPUT_IDS


def capture(commands, humidity, ticks=None):
    if ticks is None:
        ticks = [(0xffff0000 + i * 30000) & 0xffffffff for i in range(len(commands))]
    return {"volatile": True, "interval_s": 30, "samples": [{"uptime_ms": t} for t in ticks],
            "series": [{"kind": "output", "source": "OUT12_1", "signal": "actuation.percent",
                        "unit": "%", "values": commands},
                       {"kind": "sensor", "source": "SHT4x@ch0/0x44", "signal": "climate.humidity_pct",
                        "unit": "%", "values": humidity},
                       *({"kind": "output", "source": port, "signal": "actuation.percent",
                          "unit": "%", "values": [0] * len(commands)}
                         for port in sorted(FOUNDER_OUTPUT_IDS - {"OUT12_1"}))]}


def pulses(history):
    return watering_patterns(history, "OUT12_1", "SHT4x@ch0/0x44", 3)["pulses"]


class WateringPatternsTest(unittest.TestCase):
    def test_two_cycles_and_wrap(self):
        rows = pulses(capture([0, 0, 100, 0, 0, 0, 100, 100, 0, 0],
                              [49, 50, 55, 53, 54, 54, 55, 55, 55, 61]))
        self.assertEqual([p["assessment"] for p in rows], ["possible_watering", "no_sustained_rise"])
        self.assertEqual(rows[0]["sustained_rise_pp"], 3)
        self.assertLess(rows[0]["first_off_ms"], rows[0]["first_on_ms"])

    def test_measured_humidity_after_the_first_off_capture(self):
        history = capture([0, 0, 100, 0, 0, 0], [40, 40, 42, 51, 50, 49])
        history["capture"] = {"cube_id": "grova-core-001122334455", "boot_session_id": "ab" * 8}
        sensor = {**history["series"][1], "sample_age_ms": [1] * 6}
        selected = {**history, "series": [sensor]}
        def assess():
            return watering_patterns(history, "OUT12_1", sensor["source"], 3, sensor_history=selected)["pulses"][0]
        pulse = assess()
        self.assertEqual(pulse["assessment"], "possible_watering")
        self.assertEqual(pulse["after_rh_pct"], [50, 49])
        self.assertEqual(pulse["humidity_measurement_uptimes_ms"],
                         [(history["samples"][i]["uptime_ms"] - 1) & 0xffffffff for i in (0, 1, 4, 5)])
        sensor["sample_age_ms"][5] = None
        self.assertEqual(assess()["assessment"], "insufficient_evidence")
        sensor["sample_age_ms"][5] = 1
        history["series"][2]["values"][5] = 20
        self.assertEqual(assess()["assessment"], "other_output_changed")
        sensor["sample_age_ms"][3] = 0
        self.assertEqual(assess()["after_rh_pct"], [51, 50])
        self.assertEqual(assess()["assessment"], "possible_watering")

    def test_one_spike_dip_or_missing_baseline(self):
        for readings, expected in [([50, 50, 50, 57, 50], "no_sustained_rise"),
                                   ([50, 44, 50, 51, 51], "no_sustained_rise"),
                                   ([40, 43, 46, 49, 52], "humidity_already_rising"),
                                   ([50, None, 50, 57, 57], "insufficient_evidence")]:
            with self.subTest(readings=readings):
                self.assertEqual(pulses(capture([0, 0, 100, 0, 0], readings))[0]["assessment"], expected)

    def test_incomplete_and_ambiguous_pulses(self):
        for commands in ([100, 100, 0, 0, 0], [0, 0, 0, 100, 100],
                         [0, 100, None, 0, 0], [0, 0, 0, 0, 0]):
            self.assertEqual(pulses(capture(commands, [45, 45, 50, 50, 55])), [])
        self.assertEqual(pulses(capture([0, 0, 100, 0, 0], [40, 40, 45, 50, 50],
                                        [0, 30000, 90000, 120000, 150000])), [])
        self.assertEqual(pulses(capture([0, 0, 100, 0, 0], [40, 40, 45, 50, 50],
                                        [0, 30000, 60000, 90000, 150000]))[0]["assessment"],
                         "insufficient_evidence")

    def test_input_contract(self):
        for commands, readings in [([0, 20], [50, 50]), ([0, 0], [101, 50])]:
            with self.assertRaises(ValueError):
                pulses(capture(commands, readings))
        history = capture([0], [50])
        for output, sensor, delta in [("FAN1", "SHT4x@ch0/0x44", 3), ("OUT12_1", "missing", 3),
                                      ("OUT12_1", "SHT4x@ch0/0x44", float("nan"))]:
            with self.assertRaises(ValueError):
                watering_patterns(history, output, sensor, delta)

    def test_other_output_change_and_missing_output(self):
        history = capture([0, 0, 100, 0, 0], [40, 40, 45, 50, 50])
        history["series"][2]["values"][1] = 50
        self.assertEqual(pulses(history)[0]["assessment"], "other_output_changed")
        del history["series"][2]
        self.assertEqual(pulses(history)[0]["assessment"], "incomplete_output_history")

    def test_physical_observations_need_consistent_wall_time(self):
        history = capture([0, 0, 100, 0, 0], [40, 40, 45, 50, 50])
        for i, sample in enumerate(history["samples"]):
            sample["epoch_s"] = 1790000000 + 30 * i
        self.assertEqual(pulses(history)[0]["evidence_time"],
                         {"first_epoch_s": 1790000000, "last_epoch_s": 1790000120})
        for invalid_epoch in (None, 1790000000, 1790000062):
            history["samples"][2]["epoch_s"] = invalid_epoch
            self.assertIsNone(pulses(history)[0]["evidence_time"])


class JournalComparisonTest(unittest.TestCase):
    def test_clock_offsets_must_share_one_whole_second_rounding_window(self):
        cube = "grova-core-001122334455"
        history = capture([0, 0, 100, 0, 0], [40, 40, 45, 50, 50],
                          [0, 30500, 60000, 90000, 119501])
        history["capture"] = {"cube_id": cube, "boot_session_id": "ab" * 8}
        for i, sample in enumerate(history["samples"]):
            sample["epoch_s"] = 100 + 30 * i
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "cycle.sqlite"
            initialize(path, "test", 100, cube)
            observe(path, 160, "watering", "test")
            for tick, expected in ((119501, "one_observation"), (119500, "unqualified_clock")):
                # Relative to the first reading, -500 and +500 ms each
                # look plausible but cannot come from one clock offset.
                history["samples"][-1]["uptime_ms"] = tick
                report = {"pulses": pulses(history)}
                compare_observations(path, history, report, "watering")
                event, = report["pulses"]
                self.assertEqual(event["assessment"], "possible_watering")
                self.assertEqual(event["journal_comparison"]["status"], expected)
                self.assertEqual("observed_epoch_s" in event["journal_comparison"], expected == "one_observation")

    def test_clock_rollback_repeats_watering_window(self):
        cube = "grova-core-001122334455"
        history = capture([0, 0, 100, 0, 0, 0] * 2, [40, 40, 45, 50, 50, 40] * 2)
        history["capture"] = {"cube_id": cube, "boot_session_id": "0123456789abcdef"}
        for i, sample in enumerate(history["samples"]):
            sample["epoch_s"] = 100 + 30 * (i % 6)
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "cycle.sqlite"
            initialize(path, "rollback", 100, cube)
            observe(path, 160, "watering", "one observation")
            report = {"pulses": pulses(history)}
            compare_observations(path, history, report, "watering")
            self.assertEqual([p["journal_comparison"]["status"] for p in report["pulses"]],
                             ["ambiguous_capture_time"] * 2)

    def test_repeated_clock_without_second_hypothesis(self):
        cube = "grova-core-001122334455"
        for mode in ("watering", "opening"):
            commands = [0, 0, 100, 0, 0, 0] if mode == "watering" else [0] * 6
            history = capture(commands + [0] * 6, [40, 40, 45, 50, 50, 40] * 2)
            history["capture"] = {"cube_id": cube, "boot_session_id": "ab" * 8}
            history["series"].extend([
                dict(kind="sensor", source="light", signal="light.lux", unit="lx", values=[80, 80] + [120] * 10),
                dict(kind="sensor", source="air", signal="climate.co2_ppm", unit="ppm", values=[800, 800] + [700] * 10),
            ])
            with self.subTest(mode=mode), tempfile.TemporaryDirectory() as directory:
                path = Path(directory) / "cycle.sqlite"
                initialize(path, "private", 100, cube)
                observe(path, 147, mode, "private note")
                for second_start, expected in [(101, "ambiguous_capture_time"), (149, "one_observation")]:
                    for i, sample in enumerate(history["samples"]):
                        sample["epoch_s"] = (100 if i < 6 else second_start) + 30 * (i % 6)
                    if mode == "watering":
                        report = {"pulses": pulses(history)}
                        event, = report["pulses"]
                    else:
                        report = opening_patterns(history, "light", "air", 100, 50)
                        event, = report["brightenings"]
                    compare_observations(path, history, report, mode)
                    self.assertEqual(event["assessment"], "possible_" + mode)
                    self.assertEqual(event["journal_comparison"]["status"], expected)
                    self.assertEqual("observed_epoch_s" in event["journal_comparison"], expected == "one_observation")
                    self.assertNotIn("private note", str(report))

    def test_same_controller_observations_in_transition_window(self):
        history = capture([0, 0, 100, 0, 0], [40, 40, 45, 50, 50])
        cube = "grova-core-001122334455"
        history["capture"] = {"cube_id": cube, "boot_session_id": "0123456789abcdef"}
        for i, sample in enumerate(history["samples"]):
            sample["epoch_s"] = 100 + 30 * i
        history["series"].extend([
            dict(kind="sensor", source="light", signal="light.lux", unit="lx", values=[80, 80, 110, 120, 120]),
            dict(kind="sensor", source="air", signal="climate.co2_ppm", unit="ppm", values=[800, 800, 700, 700, 700]),
        ])
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "cycle.sqlite"
            initialize(path, "private", 100, cube)

            def result():
                report = {"pulses": pulses(history)}
                compare_observations(path, history, report, "watering")
                return report["pulses"][0]["journal_comparison"]

            observe(path, 130, "watering", "lower bound excluded")
            observe(path, 160, "opening", "different kind")
            self.assertEqual(result()["status"], "no_observation")
            observe(path, 190, "watering", "private note", "private.jpg")
            self.assertEqual(result(), {"status": "one_observation", "after_epoch_s": 130,
                                        "through_epoch_s": 190, "observed_epoch_s": 190})
            observe(path, 140, "watering", "second entry")
            self.assertEqual(result()["status"], "multiple_observations")
            history["capture"]["cube_id"] = "grova-core-001122334456"
            with self.assertRaisesRegex(ValueError, "identity"):
                result()
            history["capture"]["cube_id"] = cube
            history["samples"][2]["epoch_s"] = None
            self.assertEqual(result()["status"], "unqualified_clock")
            history["samples"][2]["epoch_s"] = 160
            history["series"][0]["values"] = [0] * 5
            report = opening_patterns(history, "light", "air", 100, 50)
            compare_observations(path, history, report, "opening")
            self.assertEqual(report["brightenings"][0]["journal_comparison"]["observed_epoch_s"], 160)
            earlier = Path(directory) / "earlier.sqlite"
            initialize(earlier, "prior cycle", 0, cube)
            finish(earlier, 150)
            compare_observations(earlier, history, report, "opening")
            self.assertEqual(report["brightenings"][0]["journal_comparison"], {"status": "outside_cycle"})


class OpeningPatternsTest(unittest.TestCase):
    def event(self, lux, co2, commands=None, ticks=None):
        history = capture(commands or [0] * 4, [55] * 4, ticks)
        history["series"].extend([
            dict(kind="sensor", source="light", signal="light.lux", unit="lx", values=lux),
            dict(kind="sensor", source="air", signal="climate.co2_ppm", unit="ppm", values=co2),
        ])
        return opening_patterns(history, "light", "air", 100, 50)["brightenings"]

    def test_coincident_changes_preserve_readings(self):
        readings = [751, 750, 700, 690]
        event, = self.event([90, 80, 100, 120], readings)
        self.assertEqual(event["assessment"], "possible_opening")
        self.assertEqual(event["co2_ppm"], readings)
        self.assertEqual(event["sustained_drop_ppm"], 50)

    def test_measurements_bracket_light_transition_across_rollover(self):
        history = capture([0] * 4, [55] * 4)
        history["capture"] = {"cube_id": "grova-core-001122334455", "boot_session_id": "ab" * 8}
        for i, sample in enumerate(history["samples"]):
            sample["epoch_s"] = 100 + 30 * i
        light = dict(kind="sensor", source="light", signal="light.lux", unit="lx", values=[0, 0, 120, 120])
        air = dict(kind="sensor", source="air", signal="climate.co2_ppm", unit="ppm", values=[800, 800, 700, 700])
        history["series"].extend([light, air])
        lx = {**history, "series": [{**light, "sample_age_ms": [1500] * 4}]}
        ages = [2000, 2000, 1000, 1000]
        ppm = {**history, "series": [{**air, "sample_age_ms": ages}]}
        def event(selected):
            return opening_patterns(history, "light", "air", 100, 50, light_history=lx,
                                    co2_history=selected)["brightenings"][0]
        result = event(ppm)
        self.assertEqual(result["assessment"], "possible_opening")
        self.assertEqual(result["transition_time"], {"first_epoch_s": 129, "last_epoch_s": 158})
        self.assertEqual(result["co2_measurement_uptimes_ms"][-1], (0xffff0000 + 90000 - 1000) & 0xffffffff)
        self.assertEqual(event(None)["assessment"], "insufficient_evidence")
        for before, after in [(1000, 1000), (2000, 2000), (None, 1000)]:
            ages[1:3] = [before, after]
            self.assertEqual(event(ppm)["assessment"], "insufficient_evidence")
        ppm["capture"] = {**ppm["capture"], "boot_session_id": "bc" * 8}
        with self.assertRaises(ValueError):
            event(ppm)

    def test_spikes_coverage_and_alternative_causes(self):
        lux, co2 = [90, 90, 110, 115], [800, 800, 700, 700]
        self.assertFalse(self.event([90, 90, 110, 85], co2))
        self.assertFalse(self.event(lux, co2, ticks=[0, 30000, 90000, 120000]))
        self.assertFalse(self.event(lux, co2, ticks=[0, 1, 2, 3]))
        for readings, commands, reason in [
                ([800, 800, 700, 790], [0]*4, "no_sustained_drop"),
                ([850, 800, 750, 700], [0]*4, "co2_already_falling"),
                ([800, None, 700, 700], [0]*4, "insufficient_evidence"),
                (co2, [0, 0, 100, 100], "other_output_changed"),
                (co2, [0, 0, None, 0], "incomplete_output_history")]:
            self.assertEqual(self.event(lux, readings, commands)[0]["assessment"], reason)


if __name__ == "__main__":
    unittest.main()
