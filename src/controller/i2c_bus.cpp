#include "controller/i2c_bus.h"

#include <Wire.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>

#include "boards/grova_core_s3.h"
namespace founderBus {
static SemaphoreHandle_t mutex = nullptr;
static bool mux = false, muxSeen = false;
static bool mask(uint8_t value) {
  Wire.beginTransmission(founder::MUX_ADDRESS);
  Wire.write(value);
  const bool succeeded = Wire.endTransmission() == 0;
  if (!succeeded) mux = false;
  return succeeded;
}
ProbeResult probeAddress(uint8_t address) {
  Wire.beginTransmission(address);
  const uint8_t status = Wire.endTransmission();
  if (status == 0) return ProbeResult::Present;
  if (status == 2) return ProbeResult::Absent;  // Address NACK on the pinned ESP32 Wire core.
  return ProbeResult::Failed;
}
bool probe(uint8_t address) {
  return probeAddress(address) == ProbeResult::Present;
}
void begin() {
  if (mutex) {
    return;
  }
  mutex = xSemaphoreCreateMutex();
  Wire.begin(founder::SDA, founder::SCL, 100000);
  Wire.setTimeOut(40);
  refresh();
}
void refresh() {
  if (!mutex || xSemaphoreTake(mutex, pdMS_TO_TICKS(100)) != pdTRUE) {
    return;
  }
  mux = probe(founder::MUX_ADDRESS);
  if (mux) {
    muxSeen = true;
    mux = mask(0);
  }
  xSemaphoreGive(mutex);
}
bool hasMux() {
  return mux;
}
Scope::Scope(int channel) {
  if (channel < -1 || channel > 7 || !mutex) {
    return;
  }
  locked_ = xSemaphoreTake(mutex, pdMS_TO_TICKS(100)) == pdTRUE;
  if (!locked_) {
    return;
  }
  // An unresponsive multiplexer can still have a channel selected.
  if (muxSeen) {
    ready_ = channel < 0 ? mask(0) : mux && mask(uint8_t(1U << channel));
    selectedChannel_ = channel >= 0 && ready_;
  } else {
    ready_ = channel == -1;
  }
}
Scope::~Scope() {
  if (locked_) {
    if (selectedChannel_) {
      mask(0);
    }
    xSemaphoreGive(mutex);
  }
}
}  // namespace founderBus
