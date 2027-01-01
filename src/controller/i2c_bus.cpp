#include "controller/i2c_bus.h"

#include <Wire.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>

#include "boards/grova_core_s3.h"
namespace founderBus {
static SemaphoreHandle_t mutex = nullptr;
enum class MuxState : uint8_t { Unknown, Absent, NeedsIsolation, Available };
static MuxState mux = MuxState::Unknown;
static bool mask(uint8_t value) {
  Wire.beginTransmission(founder::MUX_ADDRESS);
  const bool queued = Wire.write(value) == 1;
  const bool succeeded = Wire.endTransmission() == 0 && queued;
  mux = succeeded ? MuxState::Available : MuxState::NeedsIsolation;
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
  const auto result = probeAddress(founder::MUX_ADDRESS);
  if (result == ProbeResult::Present) {
    mask(0);
  } else if (mux == MuxState::Available || mux == MuxState::NeedsIsolation) {
    mux = MuxState::NeedsIsolation;
  } else {
    mux = result == ProbeResult::Absent ? MuxState::Absent : MuxState::Unknown;
  }
  xSemaphoreGive(mutex);
}
bool hasMux() {
  return mux == MuxState::Available;
}
const char* muxStateName() {
  switch (mux) {
    case MuxState::Unknown: return "unknown";
    case MuxState::Absent: return "absent";
    case MuxState::NeedsIsolation: return "isolation_required";
    case MuxState::Available: return "available";
  }
  return "unknown";
}
Scope::Scope(int channel) {
  if (channel < -1 || channel > 7 || !mutex) {
    return;
  }
  locked_ = xSemaphoreTake(mutex, pdMS_TO_TICKS(100)) == pdTRUE;
  if (!locked_) {
    return;
  }
  // A multiplexer may retain its channel across an MCU reset or a bus error.
  if (mux == MuxState::Available || mux == MuxState::NeedsIsolation) {
    ready_ = channel < 0 ? mask(0) : hasMux() && mask(uint8_t(1U << channel));
    selectedChannel_ = channel >= 0 && ready_;
  } else {
    ready_ = channel == -1 && mux == MuxState::Absent;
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
