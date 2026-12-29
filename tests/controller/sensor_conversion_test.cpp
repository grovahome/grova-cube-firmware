// This minimal profile checks the generated default hooks and C++11 state machine.
#include "controller/testlux_sensor.h"

#include <cassert>
#include <iostream>

using namespace founderDevices;
using Progress = SingleSensor::Progress;

struct Protocol {
  static bool identified, started;
  static float raw;
  static unsigned reads;
  static ConversionReading result;

  static bool identify(uint8_t) { return identified; }
  static bool start(uint8_t) { return started; }
  static ConversionReading read(uint8_t, float& value) {
    ++reads;
    value = raw;
    return result;
  }
};
bool Protocol::identified = true;
bool Protocol::started = true;
float Protocol::raw = 27;
unsigned Protocol::reads = 0;
ConversionReading Protocol::result = ConversionReading::Sample;

int main() {
  float value = 42;
  uint32_t stamp = 10;
  SingleConversionSensor<TestLuxProtocol, 0x23, 25> blank;
  assert(blank.step(0, value, stamp) == Progress::Failed && !blank.pending());
  assert(value == 42 && stamp == 10);

  SingleConversionSensor<Protocol, 0x23, 25> sensor;
  const auto step = [&](uint32_t now) { return sensor.step(now, value, stamp); };
  assert(step(0) == Progress::Ready);
  const uint32_t start = UINT32_MAX - 12;
  assert(step(start) == Progress::Waiting && sensor.pending());
  assert(step(start + 24) == Progress::Waiting && Protocol::reads == 0);
  assert(step(start + 25) == Progress::Sample && !sensor.pending() && Protocol::reads == 1);
  assert(value == 27 && stamp == start);
  assert(step(100) == Progress::Waiting);
  assert(step(10100) == Progress::Sample && stamp == 100);
  // A rejected conversion can't refresh the previous sample.
  Protocol::result = ConversionReading::Invalid;
  Protocol::raw = 12;
  assert(step(10200) == Progress::Waiting && step(10225) == Progress::Invalid);
  Protocol::result = ConversionReading::Sample;
  Protocol::raw = NAN;
  assert(step(10300) == Progress::Waiting && step(10325) == Progress::Invalid);
  assert(value == 27 && stamp == 100 && !sensor.pending());
  Protocol::result = ConversionReading::Failed;
  assert(step(10400) == Progress::Waiting && step(10425) == Progress::Failed);
  assert(!sensor.pending() && step(10500) == Progress::Ready);
  Protocol::started = false;
  assert(step(10600) == Progress::Failed && step(10700) == Progress::Ready);
  Protocol::started = true;
  Protocol::identified = false;
  assert(step(10800) == Progress::Failed && step(10900) == Progress::Failed);
  Protocol::identified = true;
  assert(step(11000) == Progress::Ready && step(11001) == Progress::Waiting);
  sensor.reset();
  assert(!sensor.pending() && step(11100) == Progress::Ready);
  std::cout << "Sensor kit stubs, conversion timing, wrap, invalid samples and reprobe passed\n";
}
