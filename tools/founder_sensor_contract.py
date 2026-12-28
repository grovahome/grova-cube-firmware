"""Physical quantities shared by the firmware, dashboard and offline gateway tools."""

import re
from typing import NamedTuple, Optional


class PhysicalSignal(NamedTuple):
    number: int
    unit: str
    minimum: int  # Inclusive MQTT bounds. Local chips may have narrower limits.
    maximum: int
    suffix: str
    example: float
    target: Optional[float]  # None means the operator must choose a target.
    band: float
    hysteresis: float
    environment_key: str  # Stable status.environment property, independent of display names.


# Append only. Existing firmware IDs, node IDs and broker ACLs depend on the
# numbers and suffixes. Run python tools/generate_physical_signals.py after edits.
PHYSICAL_SIGNALS = {
    "climate.temperature_c": PhysicalSignal(0, "C", -80, 150, "t", 21.5, 24, 4, 0.5, "temperature_c"),
    "climate.humidity_pct": PhysicalSignal(1, "%", 0, 100, "h", 47.5, 65, 10, 2, "humidity_pct"),
    "climate.pressure_hpa": PhysicalSignal(2, "hPa", 100, 1300, "p", 1013, None, 10, 1, "pressure_hpa"),
    "climate.co2_ppm": PhysicalSignal(3, "ppm", 0, 1000000, "c", 450, 800, 400, 50, "co2_ppm"),
    "light.lux": PhysicalSignal(4, "lx", 0, 200000, "l", 300, 10000, 5000, 500, "lux"),
    "light.uv_index": PhysicalSignal(5, "index", 0, 100, "u", 3.5, None, 1, 0.1, "uv_index"),
    "distance.mm": PhysicalSignal(6, "mm", 0, 100000, "d", 350, 300, 50, 5, "distance_mm"),
}
SENSOR_BOUNDS = {"VL53L0X": ("distance.mm", 30, 2000)}


class UnitConversion(NamedTuple):
    """Convert a sampler value to the wire unit, preserving exact boundary ratios."""
    numerator: int
    denominator: int = 1
    offset: int = 0

    def convert(self, value):
        return (value - self.offset) * self.numerator / self.denominator


# Input units are explicit gateway choices. The Core always receives the wire unit.
GATEWAY_CONVERSIONS = {
    "climate.temperature_c": {"F": UnitConversion(5, 9, 32)},
    "climate.pressure_hpa": {"Pa": UnitConversion(1, 100), "kPa": UnitConversion(10)},
    "distance.mm": {"cm": UnitConversion(10), "m": UnitConversion(1000)},
}

# Preserve the standalone gateway and backup tools' three-field API.
SIGNALS = {name: (s.unit, s.minimum, s.maximum) for name, s in PHYSICAL_SIGNALS.items()}


def check_policy_timing(policy):
    """Reject impossible new proposals without invalidating older archives."""
    if not isinstance(policy, dict) or type(policy.get("quorum")) is not int or policy["quorum"] < 1:
        raise ValueError("Expected a positive source quorum")
    sources = policy.get("sources")
    if not isinstance(sources, list) or not all(isinstance(s, str) and s for s in sources):
        raise ValueError("Expected source IDs for the quorum check")
    if policy["quorum"] > sum(not source.startswith("mqtt/") for source in sources):
        raise ValueError("Quorum requires enough sources with known sample times")


def unique_fields(fields):
    result = dict(fields)
    if len(fields) != len(result):
        raise ValueError("Duplicate telemetry key")
    return result


def node_input_id(node, signal):
    if not re.fullmatch(r"[0-9A-F]{12}", node) or signal not in PHYSICAL_SIGNALS:
        raise ValueError("Choose a 12-digit uppercase hardware ID and a supported signal")
    return "n" + node.lower() + PHYSICAL_SIGNALS[signal].suffix
