"""Exercise the local JSON-lines protocol against the native Founder application."""

import json
import subprocess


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
    print("Virtual Core sensor recovery, time, Pause, analog outputs and strict JSON lines passed")
