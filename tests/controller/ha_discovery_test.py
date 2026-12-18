"""Render discovery templates against the controller's own VPD packets."""

import json
from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "tools"))
from founder_ha_discovery import discovery_payload


def check_discovery(capture):
    from jinja2 import StrictUndefined
    from jinja2.sandbox import ImmutableSandboxedEnvironment

    cube = "grova-core-001122334455"
    air = "climate.air_vpd_kpa"
    measured = "climate.leaf_vpd_kpa"
    estimated = "climate.leaf_vpd_estimated_kpa"
    first, lost, recovered = map(json.loads, capture.read_text(encoding="utf-8").splitlines())
    row = first["items"][0]
    source = row["source"]
    sample = next(signal for signal in row["signals"] if signal["id"] == air)
    selected = [(source, quantity) for quantity in (air, measured, estimated)]
    components = discovery_payload(cube, selected)["components"]
    defaults = discovery_payload(cube)["components"]
    assert all(components[key] == value for key, value in defaults.items())
    virtual = [entry for key, entry in components.items() if key not in defaults]
    assert len(virtual) == len({entry["unique_id"] for entry in virtual}) == 3
    for entry in virtual:
        assert entry["state_topic"] == f"grova/v1/cubes/{cube}/virtual-signals"
        assert entry["unit_of_measurement"] == "kPa" and entry["expire_after"] == 30
        assert source.replace("/", "_") in entry["unique_id"]
    env = ImmutableSandboxedEnvironment(undefined=StrictUndefined)
    air_view, measured_view, estimate_view = [env.from_string(item["value_template"]) for item in virtual]
    assert float(air_view.render(value_json=first)) == sample["value"]
    assert air_view.render(value_json=lost) == "None"
    again = next(s for s in recovered["items"][0]["signals"] if s["id"] == air)
    assert float(air_view.render(value_json=recovered)) == again["value"]

    def packet(*signals):
        return dict(first, items=[dict(row, name="Renamed", signals=list(signals))])

    mixed = packet(dict(sample, id=estimated, value=1.2), dict(sample, value=0),
                   dict(sample, id=measured, value=1.6))
    assert [view.render(value_json=mixed) for view in (air_view, measured_view, estimate_view)] == ["0", "1.6", "1.2"]
    assert measured_view.render(value_json=packet(dict(sample, id=estimated))) == "None"
    other = dict(row, source="virtual/1111222233334444/1")
    assert float(air_view.render(value_json=dict(first, items=[other, row]))) == sample["value"]
    for invalid in (None, {}, dict(first, settings_ok=False), dict(first, settings_ok=1),
                    dict(first, version=True), dict(first, items=[]), dict(first, items=[other]),
                    dict(first, items=[row, row]), dict(first, items=[dict(row, signals=None)]),
                    packet(sample, sample), packet({"id": air}), packet(dict(sample, quality="STALE")),
                    packet(dict(sample, unit="Pa")), packet(dict(sample, age_ms=10000)),
                    packet(dict(sample, sampled_at_ms=-1)), packet(dict(sample, value="2.1")),
                    packet(dict(sample, value=True)), packet(dict(sample, value=float("inf")))):
        assert air_view.render(value_json=invalid) == "None"

    legacy = "virtual/001122334455/1"
    assert len(discovery_payload(cube, [(legacy, air)])["components"]) == 6
    for invalid in (selected * 2, [(source, "climate.temperature_c")], [(source + "\n", air)],
                    [("virtual/112233445566/1", air)], [("virtual/0000000000000000/1", air)],
                    [("virtual/1111222233334444/4294967296", air)],
                    [(f"virtual/1111222233334444/{n}", air) for n in range(1, 10)]):
        try:
            discovery_payload(cube, invalid)
        except ValueError:
            continue
        raise AssertionError(invalid)
    print("Home Assistant VPD discovery passed with controller telemetry, loss, recovery and invalid snapshots")


if __name__ == "__main__":
    check_discovery(Path(sys.argv[1]))
