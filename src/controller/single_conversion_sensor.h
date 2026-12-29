#pragma once

#include <math.h>

#include "controller/single_sensor.h"

namespace founderDevices {
enum class ConversionReading : uint8_t { Sample, Invalid, Failed };

// One stateless chip protocol per model, one state machine per port. Suitable
// for a single, fixed-duration conversion with no boot/configuration sequence.
template <class Protocol, uint8_t ChipAddress, uint16_t ConversionMs>
class SingleConversionSensor final : public SingleSensor {
 public:
  static constexpr uint8_t Address = ChipAddress;

  bool pending() const override { return phase_ == Phase::Converting; }
  void reset() override {
    phase_ = Phase::Identify;
    issue_ = Issue::None;
  }

  Progress step(uint32_t now, float& value, uint32_t& sampledAtMs) override {
    if (phase_ == Phase::Identify) {
      if (!Protocol::identify(Address)) return Progress::Failed;
      phase_ = Phase::Idle;
      return Progress::Ready;
    }
    if (phase_ == Phase::Idle) {
      // The lane could have been disconnected since the last sample.
      if (!Protocol::identify(Address) || !Protocol::start(Address)) return failed();
      startedAt_ = now;
      phase_ = Phase::Converting;
      return Progress::Waiting;
    }
    if (now - startedAt_ < ConversionMs) return Progress::Waiting;

    float next = NAN;
    const auto result = Protocol::read(Address, next);
    if (result == ConversionReading::Failed) return failed();
    phase_ = Phase::Idle;
    if (result != ConversionReading::Sample || !isfinite(next)) return Progress::Invalid;
    value = next;
    sampledAtMs = startedAt_;  // A late poll must never extend sample lifetime.
    return Progress::Sample;
  }

 private:
  enum class Phase : uint8_t { Identify, Idle, Converting };
  Phase phase_ = Phase::Identify;
  uint32_t startedAt_ = 0;

  Progress failed() {
    reset();
    return Progress::Failed;
  }
};
}  // namespace founderDevices
