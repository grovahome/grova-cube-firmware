// Standalone host fixture. Seed the private measurement cache in this
// translation unit so the firmware has no test hook or alternate serializer.
#include "controller/devices.cpp"

#include <cassert>
#include <cstring>
#include <iostream>

unsigned long millis() { return 4000000000UL; }
void delay(unsigned long) { assert(false); }

// New single-value protocols can share the same quantity and unit.
static float exampleReading(SignalId id) {
  switch (id) {
    case SIGNAL_CLIMATE_TEMPERATURE_C: return 23.56f;
    case SIGNAL_CLIMATE_HUMIDITY_PCT: return 64.78f;
    case SIGNAL_CLIMATE_PRESSURE_HPA: return 1013.25f;
    case SIGNAL_CLIMATE_CO2_PPM: return 1234.0f;
    case SIGNAL_LIGHT_LUX: return 12345.67f;
    case SIGNAL_LIGHT_UV_INDEX: return 4.21f;
    case SIGNAL_DISTANCE_MM: return 425.0f;
    case SIGNAL_COUNT: return NAN;
  }
  assert(false);
  return NAN;
}

int main(int argc, char** argv) {
  using namespace founderDevices;
  const bool bmp = argc == 2 && !std::strcmp(argv[1], "bmp");
  if (argc != 1 && !bmp) return 2;
  begin();
  unsigned count = 0;
  for (auto& device : devices) {
    // A device on the root bus would mask its address on every mux channel.
    if (device.lane < 0) continue;
    device.present = true;
    device.isBmp = bmp && device.type == BOSCH;
    markReady(device);
    for (int n = 0; n < SIGNAL_COUNT; ++n) {
      const auto signal = static_cast<SignalId>(n);
      assert(supportsReference({device.source, signal}) == supported(device, signal));
    }
    if (hasSerial(device)) {
      rememberSerial(device, count + 1);
      loadBinding(device);
    }
    const bool temperature = supported(device, SIGNAL_CLIMATE_TEMPERATURE_C);
    const bool humidity = supported(device, SIGNAL_CLIMATE_HUMIDITY_PCT);
    saveSample(device, temperature ? exampleReading(SIGNAL_CLIMATE_TEMPERATURE_C) : NAN,
               humidity ? exampleReading(SIGNAL_CLIMATE_HUMIDITY_PCT) : NAN,
               exampleReading(model(device).extra), millis() - 1234);
    ++count;
  }
  String catalog;
  assert(count == catalog::ChannelCount * catalog::CandidateCount && appendJson(catalog));
  for (auto& device : devices) release(device);
  std::cout << catalog.c_str();
}
