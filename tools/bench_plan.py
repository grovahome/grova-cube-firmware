"""Plan templates and limits shared by Founder bench preparation and evidence review."""

from decimal import Decimal

from analyze_off_trace import measurement
from check_rtc_retention import MAX_INTERVAL_MS, integer
from check_sensor_recovery import ADDRESSES, PHYSICAL_SIGNALS, SOURCE
from fan_stall_evidence import window
from record_soak import FOUNDER_OUTPUT_IDS, OTA_SLOTS, UINT32_MAX

TRACE_FIELDS = ("channels", "max_gap_ms", "time_uncertainty_ms", "min_pulse_ms")
RAILS = {"H2_1", "H2_2", "H2_3", "U10_VIN", "U10_EN", "3V3"}
STRAPS = {"GPIO0", "GPIO46"}


def needs_descriptors(source):
    return isinstance(source, str) and source.startswith(("SHT4x@", "SCD41@"))


def require_text(row, *fields):
    for key in fields:
        if not isinstance(row.get(key), str) or not row[key].strip():
            raise ValueError(f"Missing {key}")


def voltage_bands(limits, pins):
    if not isinstance(limits, dict) or limits.keys() != pins:
        raise ValueError("Expected voltage limits for every measurement point")
    bands = {pin: window(limits[pin]) for pin in sorted(pins)}
    for pin, (low, high) in bands.items():
        if low >= high:
            raise ValueError(f"Empty voltage range for {pin}")
        if pin in STRAPS and not low <= 0 <= high < Decimal("3.3"):
            raise ValueError("Expected a declared LOW range for both straps")
    # Distinguish powered rails from a dead rail without assuming an EN circuit or tolerance.
    if pins == RAILS:
        for pin in ("H2_1", "H2_2", "U10_VIN", "3V3"):
            nominal = Decimal("3.3") if pin == "3V3" else 5
            low, high = bands[pin]
            if not 0 < low <= nominal <= high:
                raise ValueError(f"Invalid nominal supply range for {pin}")
        low, high = bands["H2_3"]
        if not low <= 0 <= high < bands["H2_2"][0] or bands["U10_EN"][0] <= 0:
            raise ValueError("Expected separate unpowered H2 pin 3 and active U10 EN ranges")
    return bands


def stage_plan(name):
    if name in ("power", "manual"):
        pins = RAILS if name == "power" else STRAPS
        return {"limits_v": {pin: [None, None] for pin in sorted(pins)}}
    if name in ("reset", "ota"):
        plan = dict.fromkeys(TRACE_FIELDS)
        plan["channels"] = {pin: [None]*3 for pin in sorted(FOUNDER_OUTPUT_IDS)}
        if name == "ota":
            plan["slot"] = None
        return plan
    if name == "rtc":
        return dict(min_duration_ms=None, max_error_ms=None)
    if name in ("sensor", "bus"):
        return dict(source=None, signal=None, max_loss_to_sample_ms=None, max_reconnect_to_sample_ms=None)
    if name in ("FAN1", "FAN2"):
        return dict(levels_pct=[None]*3, max_cutoff_ms=None, max_gap_ms=None, time_uncertainty_ms=None, min_off_ms=None)
    raise ValueError(f"Unknown bench stage {name}")


def check_trace_plan(name, plan):
    gap, skew = map(measurement, (plan["max_gap_ms"], plan["time_uncertainty_ms"]))
    if skew < 0 or gap <= 2 * skew:
        raise ValueError("The sampling gap must exceed twice the nonnegative timestamp uncertainty")
    if name in ("reset", "ota"):
        channels = plan["channels"]
        if not isinstance(channels, dict) or channels.keys() != FOUNDER_OUTPUT_IDS:
            raise ValueError("Expected all seven output channels")
        for port, levels in channels.items():
            if not isinstance(levels, list) or len(levels) != 3:
                raise ValueError(f"Expected three threshold fields for {port}")
            off, on, error = map(measurement, levels)
            if off == on or error < 0:
                raise ValueError(f"Invalid OFF, ON or absolute error for {port}")
        if measurement(plan["min_pulse_ms"]) <= 2 * skew:
            raise ValueError("Minimum pulse must exceed twice the timestamp uncertainty")
        if name == "ota" and plan["slot"] not in OTA_SLOTS:
            raise ValueError("Expected the original OTA slot")
    else:
        levels = plan["levels_pct"]
        if not isinstance(levels, list) or len(levels) != 3:
            raise ValueError("Expected OFF, ON and absolute error for the measured duty")
        off, on, error = map(measurement, levels)
        if not 0 <= off < on <= 100 or not 0 <= error <= 100:
            raise ValueError("Invalid percentage thresholds")
        # Even 0% and 100% must be able to confirm OFF and ON with the declared error.
        if error > off or on + error > 100:
            raise ValueError("Duty uncertainty prevents confirmation of OFF or ON within 0–100%")
        if min(measurement(plan["max_cutoff_ms"]), measurement(plan["min_off_ms"])) <= 0:
            raise ValueError("Expected positive cutoff limit and OFF interval")


def check_stage_plan(name, plan):
    if not isinstance(plan, dict) or plan.keys() != stage_plan(name).keys():
        raise ValueError("Missing or unexpected plan fields")
    if name in ("power", "manual"):
        voltage_bands(plan["limits_v"], RAILS if name == "power" else STRAPS)
    elif name == "rtc":
        integer(plan["min_duration_ms"], 1, MAX_INTERVAL_MS, "min_duration_ms")
        integer(plan["max_error_ms"], 0, MAX_INTERVAL_MS, "max_error_ms")
    elif name in ("sensor", "bus"):
        require_text(plan, "source", "signal")
        match = SOURCE.fullmatch(plan["source"])
        if (not match or int(match[3], 16) not in ADDRESSES.get(match[1], ())
                or plan["signal"] not in PHYSICAL_SIGNALS or match[1] not in PHYSICAL_SIGNALS[plan["signal"]][1]):
            raise ValueError("Select a supported physical source, lane, address and signal")
        for field in ("max_loss_to_sample_ms", "max_reconnect_to_sample_ms"):
            integer(plan[field], 1, UINT32_MAX, field)
    else:
        check_trace_plan(name, plan)
