// This profile adds one single-value driver to a temporary copy of the catalogue.
// The sensor loop, rule evaluator, descriptors, status and history use production code.
#include <Arduino.h>
#include <Wire.h>
#include <cassert>
#include <iostream>

#include "controller/single_sensor.h"

namespace founderDevices {
class TestLux final : public SingleSensor {
 public:
  static constexpr uint8_t Address = 0x23;

  Progress step(uint32_t now, float& value, uint32_t& sampledAt) override {
    if (!ready_) {
      ready_ = true;
      return Progress::Ready;
    }
    if (Wire.requestFrom(Address, uint8_t(1)) != 1) return Progress::Failed;
    value = Wire.read();
    sampledAt = now;
    return Progress::Sample;
  }
  bool pending() const override { return false; }
  void reset() override { ready_ = false; }

 private:
  bool ready_ = false;
};
}  // namespace founderDevices

#include "controller/devices.cpp"

static uint32_t nowMs = 0;
unsigned long millis() { return nowMs; }
void delay(unsigned long) { assert(false); }

static void scan() {
  for (unsigned step = 0; step < 3000; ++step) {
    nowMs += 5;
    founderDevices::loop();
    assert(Wire.mask == 0);
  }
}

int main() {
  using namespace founderDevices;
  const SignalRef first{"TestLux@ch1/0x23", SIGNAL_LIGHT_LUX};
  const SignalRef second{"TestLux@ch4/0x23", SIGNAL_LIGHT_LUX};
  assert(supportsReference(first) && !supportsReference({first.source, SIGNAL_DISTANCE_MM}));
  founderBus::begin();
  signalRegistry_begin();
  begin();
  String drivers;
  assert(descriptorJson(drivers, "cube", "boot"));
  assert(drivers.indexOf(R"("model":"TestLux","address":35,"signals":["light.lux"])") >= 0);

  founderAutomation::Config config;
  config.count = 1;
  auto& rule = config.rules[0];
  strcpy(rule.source, first.source);
  rule.signal = founderAutomation::physicalQuantityId(first.quantity);
  rule.target = 20;
  rule.band = 100;
  rule.delaySeconds = 0;
  assert(founderAutomation::valid(config, true, false, 0));
  founderAutomation::State state;
  const auto demand = [&]() {
    return founderAutomation::evaluate(config, state, nowMs, true, [](unsigned id, const char* source) {
      return readSignal(founderAutomation::physicalSignalId(id), source);
    });
  };
  const auto history = []() {
    static int count;
    count = 0;
    forEachSignal(nowMs, [](const char* source, SignalId id, const SignalSample& sample) {
      if (id == SIGNAL_LIGHT_LUX && sample.quality == grovaSignal::Quality::Valid) {
        assert(sample.value == (!strcmp(source, "TestLux@ch1/0x23") ? 70 : 110));
        ++count;
      }
    });
    return count;
  };

  Wire.testLuxMask = (1 << 1) | (1 << 4);
  scan();
  String inventory;
  assert(appendJson(inventory) && inventory.indexOf(first.source) >= 0 && inventory.indexOf(second.source) >= 0);
  assert(readInstance(first).value == 70 && readInstance(second).value == 110);
  assert(signalRegistry_read(first.quantity).value == 70 && history() == 2 && demand().percent == 50);
  Wire.testLuxMask = 1 << 4;
  scan();
  assert(signalRegistry_read(first.quantity).value == 110 && history() == 1 && demand().missingMask == 1);
  Wire.testLuxMask |= 1 << 1;
  scan();
  assert(signalRegistry_read(first.quantity).value == 70 && history() == 2 && demand().percent == 50);
  std::cout << "Additional I2C sensor profile, exact rule, history, loss and recovery passed\n";
}
