"""Exercise the local JSON-lines protocol against the native Founder application."""

import json
from pathlib import Path
import subprocess
import sys
import tempfile


def check_virtual_core(root, binary):
    def replay(actions):
        lines = [item if isinstance(item, str) else json.dumps(item) for item in actions]
        result = subprocess.run([binary, "--virtual-core"], cwd=root, input="\n".join(lines), text=True,
                                capture_output=True, timeout=30, check=True)
        replies = [json.loads(row) for row in result.stdout.splitlines()]
        assert len(replies) == len(actions)
        return replies

    sample = {"sample": {"climate.temperature_c": 27, "climate.humidity_pct": 65, "climate.pressure_hpa": 1013,
                         "light.lux": 1000, "light.uv_index": 1.5, "climate.co2_ppm": 450, "distance.mm": 375}}
    status = {"status": True}
    replies = replay([status, sample, {"pause": False}, {"advance_ms": 9999}, {"advance_ms": 1},
                      sample, {"sample": {"distance.mm": None}}, {"sample": {"distance.mm": 325}},
                      {"clock_synced": False}, {"clock_synced": True}, {"pause": True}, status])
    assert all(row["ok"] for row in replies), replies
    boot, loaded, active, fresh, stale, recovered, missing, returned, unsynced, synced, paused, end = replies
    off = {"0_10V_OUT_1": 0, "0_10V_OUT_2": 0}
    assert boot["pause"] and boot["elapsed_ms"] == 0 and boot["outputs"] == off
    assert all(item["quality"] == "MISSING" for item in boot["signals"].values())
    assert loaded["pause"] and loaded["outputs"] == off
    for key, value in sample["sample"].items():
        assert loaded["signals"][key]["value"] == value and loaded["signals"][key]["quality"] == "OK"
    assert loaded["signals"]["distance.mm"]["source"] == "VL53L0X@ch0/0x29"
    assert not active["pause"] and active["outputs"] == {"0_10V_OUT_1": 75, "0_10V_OUT_2": 75}
    assert fresh["signals"]["distance.mm"]["age_ms"] == 9999 and fresh["outputs"] == active["outputs"]
    assert stale["elapsed_ms"] == 10000 and stale["epoch_s"] == boot["epoch_s"] + 10
    assert all(item["quality"] == "STALE" and item["value"] is None for item in stale["signals"].values())
    assert stale["outputs"] == {"0_10V_OUT_1": 20, "0_10V_OUT_2": 0}
    assert recovered["outputs"] == active["outputs"]
    assert missing["signals"]["distance.mm"]["quality"] == "MISSING"
    assert missing["outputs"] == {"0_10V_OUT_1": 75, "0_10V_OUT_2": 0}
    assert returned["outputs"] == {"0_10V_OUT_1": 75, "0_10V_OUT_2": 25}
    assert not unsynced["clock_synced"] and unsynced["epoch_s"] == 0 and unsynced["outputs"] == off
    assert synced == returned
    assert paused == end and paused["pause"] and paused["outputs"] == off

    # Malformed lines never partially publish, change Pause or advance time.
    invalid = ["", "{" * 1025, '{"pause":true,"pause":false}', '{"pause":false}{}',
               {"pause": False, "advance_ms": 1}, {"pause": 0}, {"status": 1},
               {"cmd": "configure_equipment"}, {"advance_ms": 3600001}, {"advance_ms": -1},
               {"sample": {"climate.temperature_c": 40, "distance.mm": 29}},
               {"sample": {"distance.mm": 2001}}, {"sample": {"distance.mm": 300.5}},
               {"sample": {"climate.humidity_pct": True}}, {"sample": {"light.lux": "42"}},
               {"sample": {"unknown": 1}}, '{"sample":{"distance.mm":500,"distance.mm":30}}']
    first, *errors, last, low, high = replay([status, *invalid, status, {"sample": {"distance.mm": 30}},
                                             {"sample": {"distance.mm": 2000}}])
    assert first == last == boot
    for row in errors:
        assert row.pop("error") and not row.pop("ok") and dict(row, ok=True) == boot
    assert low["signals"]["distance.mm"]["value"] == 30 and high["signals"]["distance.mm"]["value"] == 2000
    check_sensor_timing(replay, sample)
    check_scenarios(root, binary)
    print("Virtual Core plug/unplug, late samples, timing, recovery, Pause, outputs and scenario checks passed")


def check_sensor_timing(replay, sample):
    temperature, distance = "climate.temperature_c", "distance.mm"
    sht, laser = "SHT4x@ch0/0x44", "VL53L0X@ch0/0x29"

    def delayed(age, values):
        return {"delayed_sample": {"age_ms": age, "values": values}}

    # Rejected actions have no side effects on either the connection or any reading.
    def unchanged(before, actions):
        rows = replay([*before, {"status": True}, *actions, {"status": True}])
        assert all(row["ok"] for row in rows[:len(before)])
        initial = rows[len(before)]
        assert rows[-1] == initial
        for row in rows[len(before) + 1:-1]:
            assert row.pop("error") and not row.pop("ok") and dict(row, ok=True) == initial

    unchanged([sample, {"pause": False}, {"advance_ms": 2}], [
        {"plug": laser}, {"plug": "VL53L0X@ch1/0x29"}, {"unplug": "VL53L0X@ch1/0x29"},
        {"plug": True}, {"unplug": laser + "\0other"}, {"unplug": "VL53L0X@ch7/0x29"},
        delayed(3, {distance: 350}), delayed(1, {}), delayed(1, {distance: None}),
        delayed(1, {temperature: 28, distance: 29}), delayed(2, {temperature: 21}),
        {"delayed_sample": {"age_ms": 1, "values": {distance: 350}, "other": 3}},
        *[delayed(age, {distance: 350}) for age in (False, 0, -1, 1.5, "1")],
    ])
    unplug = [sample, {"advance_ms": 1}, {"unplug": sht}]
    unchanged(unplug, [{"unplug": sht}, {"sample": {distance: 310, temperature: 18}},
                       {"sample": {"climate.humidity_pct": 40}}, delayed(1, {temperature: 21})])
    unchanged([*unplug, {"plug": sht}, {"advance_ms": 1}], [delayed(2, {temperature: 19})])
    unchanged([sample, {"advance_ms": 2}, {"sample": {distance: None}}, {"advance_ms": 3}],
              [delayed(3, {distance: 500}), delayed(4, {distance: 500})])
    unchanged([{"advance_ms": 2}, {"sample": {distance: 300}}, {"advance_ms": 1}],
              [delayed(2, {temperature: 25, distance: 350})])

    # Every fixture port maps to a real signal, including the shared SHT4x.
    status = replay([{"status": True}])[0]
    ports = [key for key, connected in status["connections"].items() if connected]
    assert len(ports) == 6
    for port in ports:
        rows = replay([sample, {"unplug": port}, sample, {"plug": port}, sample])
        assert [row["ok"] for row in rows] == [True, True, False, True, True]
        assert rows[2]["error"] == "NOT_CONNECTED"
        assert not rows[1]["connections"][port] and rows[-1]["connections"][port]
        assert all(row["pause"] and not any(row["outputs"].values()) for row in rows)

    # A first response can already be stale when it arrives. The wall clock
    # does not affect age, including when it is unavailable across a boundary.
    rows = replay([{"pause": False}, {"clock_synced": False}, {"advance_ms": 9999},
                   {"advance_ms": 1}, delayed(10000, {temperature: 27, distance: 375}),
                   {"clock_synced": True}, {"pause": True}, {"unplug": laser},
                   {"plug": laser}, sample, {"pause": False}])
    assert all(row["ok"] for row in rows)
    assert rows[4]["epoch_s"] == 0 and rows[5]["epoch_s"] == rows[0]["epoch_s"] + 10
    for key in (temperature, distance):
        assert rows[5]["signals"][key]["age_ms"] == 10000
        assert rows[5]["signals"][key]["quality"] == "STALE"
    assert rows[5]["outputs"] == {"0_10V_OUT_1": 20, "0_10V_OUT_2": 0}
    assert all(row["pause"] and not any(row["outputs"].values()) for row in rows[6:10])
    assert rows[-1]["outputs"] == {"0_10V_OUT_1": 75, "0_10V_OUT_2": 75}


def check_scenarios(root, binary):
    runner = [sys.executable, root / "tests/controller/virtual_core.py", "--harness", Path(binary).resolve(), "--check"]
    subprocess.run(runner, cwd=root, check=True, timeout=30)
    with tempfile.TemporaryDirectory() as directory:
        path = Path(directory) / "scenario.jsonl"
        for line, error in (
            ('{"action":{"pause":false},"expect":{"pause":true}}', "line 2.pause"),
            ('{"action":{"status":true},"expect":{"elapsed_ms":false}}', "line 2.elapsed_ms"),
            ('{"action":{"status":true},"expect":{"signals":{"unknown":null}}}', "line 2.signals.unknown"),
            ('{"action":{"unplug":"none"},"expect":{"pause":true}}', "line 2.ok"),
            ('{"action":{"status":true,"status":true},"expect":{"ok":true}}', "duplicate field"),
            ('{"action":{"status":true},"expect":{}}', "nonempty expectation"),
            ('{"action":{"status":true},"expect":{"ok":false}}', "error code"),
        ):
            path.write_text('{"action":{"status":true},"expect":{"pause":true}}\n' + line, encoding="utf-8")
            result = subprocess.run([*runner, path], cwd=root, text=True, capture_output=True, timeout=10)
            assert result.returncode == 1 and error in result.stderr, result
