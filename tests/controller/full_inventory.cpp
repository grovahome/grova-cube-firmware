// Standalone host fixture. Seed the private measurement cache in this
// translation unit so the firmware has no test hook or alternate serializer.
#include "controller/devices.cpp"

#include <cassert>
#include <iostream>

unsigned long millis() { return 4000000000UL; }
void delay(unsigned long) { assert(false); }

int main() {
  using namespace founderDevices;
  begin();
  unsigned count = 0;
  for (auto& device : devices) {
    // A device on the root bus would mask its address on every mux channel.
    if (device.lane < 0) continue;
    device.present = true;
    markReady(device);
    if (hasSerial(device)) {
      rememberSerial(device, count + 1);
      loadBinding(device);
    }
    const bool climate = supported(device, SIGNAL_CLIMATE_TEMPERATURE_C);
    const float extra = device.type == BOSCH ? 1013.25f : device.type == SCD ? 1234.0f :
                        device.type == VEML ? 12345.67f : device.type == LTR ? 4.21f : NAN;
    saveSample(device, climate ? 23.56f : NAN, climate ? 64.78f : NAN, extra, millis() - 1234);
    ++count;
  }
  String catalog;
  assert(count == 64 && appendJson(catalog));
  std::cout << catalog.c_str();
}
