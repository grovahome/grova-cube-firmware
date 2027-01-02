"""Offline inventory checked against both Bosch variants by the native tests."""

from founder_sensor_contract import PHYSICAL_SIGNALS

# Each model has one or more I²C addresses and physical measurement IDs.
# BME280 and BMP280 share the same probe. Other models need distinct addresses.
MODELS = {
    "SHT4x": ((0x44, 0x45), ("climate.temperature_c", "climate.humidity_pct")),
    "SCD41": ((0x62,), ("climate.temperature_c", "climate.humidity_pct", "climate.co2_ppm")),
    "AHT20": ((0x38,), ("climate.temperature_c", "climate.humidity_pct")),
    "BMP280": ((0x76, 0x77), ("climate.temperature_c", "climate.pressure_hpa")),
    "BME280": ((0x76, 0x77), ("climate.temperature_c", "climate.humidity_pct", "climate.pressure_hpa")),
    "VEML7700": ((0x10,), ("light.lux",)),
    "LTR390": ((0x53,), ("light.uv_index",)),
    "VL53L0X": ((0x29,), ("distance.mm",)),
}

ADDRESSES = {model: addresses for model, (addresses, _) in MODELS.items()}
SIGNAL_MODELS = {
    signal: (spec.unit, tuple(model for model, (_, signals) in MODELS.items() if signal in signals))
    for signal, spec in PHYSICAL_SIGNALS.items()
}
