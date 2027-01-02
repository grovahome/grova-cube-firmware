#pragma once

struct temp_sensor_config_t {};
#define TSENS_CONFIG_DEFAULT() {}

namespace testTemperature {
inline int configResult = 0, startResult = 0, readResult = 0;
inline float celsius = 42.5f;
inline unsigned reads = 0;
}  // namespace testTemperature

inline int temp_sensor_set_config(temp_sensor_config_t) { return testTemperature::configResult; }
inline int temp_sensor_start() { return testTemperature::startResult; }
inline int temp_sensor_read_celsius(float* celsius) {
  ++testTemperature::reads;
  *celsius = testTemperature::celsius;
  return testTemperature::readResult;
}
