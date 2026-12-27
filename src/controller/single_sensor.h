#pragma once

#include <stdint.h>

namespace founderDevices {
// One instance per bus position. The device service owns Wire, mux selection,
// scheduling, freshness and publication. Drivers never delay or select a port.
class SingleSensor {
 public:
  enum class Progress : uint8_t {
    Waiting,  // More work pending. Yield the bus until the next step.
    Ready,    // Identity and configuration verified. Start normal sampling.
    Sample,   // A new reading with its own measurement timestamp.
    Invalid,  // Measurement completed without a usable result.
    Failed    // Restart identification on the next probe.
  };
  virtual Progress step(uint32_t now, float& value, uint32_t& sampledAtMs) = 0;
  virtual bool pending() const = 0;
  virtual void reset() = 0;  // Local state only. The bus may be unavailable.

 protected:
  ~SingleSensor() = default;  // Statically allocated by the catalogue.
};
}  // namespace founderDevices
