#pragma once

#include "controller/i2c_bus.h"
#include "controller/soil_memory.h"

namespace founderDevices {
// Optional memory diagnostics only. Never alter SHT readings, offsets or binding.
// The caller verifies the SHT address, mux and root inventory before each step.
class ClimateMemory {
 public:
  bool poll(unsigned lane, uint32_t now, uint64_t serial) {
    using founderBus::ProbeResult;
    using namespace founderModules;
    if (chip_ != serial || (phase_ && now - started_ >= 5000)) *this = {};
    if (!phase_) {
      if (done_ && now - started_ < 10000) return false;
      started_ = now;
      chip_ = serial;
    }
    founderBus::Scope bus(lane);
    if (!bus) return finish(nullptr);
    if (phase_ < 3) {
      // Ignore lone lux sensors and ports shared with a possible Soil.
      const uint8_t addresses[] = {0x50, 0x54, 0x5C};
      if (founderBus::probeAddress(addresses[phase_]) !=
          (phase_ ? ProbeResult::Present : ProbeResult::Absent)) return finish(nullptr);
    } else if (phase_ == 3) {
      if (!readModulePage(0x5C, 0, id_)) return finish("io_error");
    } else {
      uint8_t bytes[PageBytes];
      if (phase_ <= 5) {
        if (!readModulePage(0x54, phase_ == 4 ? 0 : SlotBytes, bytes)) return finish("io_error");
        bool blank = true;
        for (auto b : bytes) blank &= b == 0xFF;
        empty_[phase_ - 4] = blank;
      } else {
        if (!readModulePage(0x5C, 0, bytes) || memcmp(id_, bytes, PageBytes)) return finish("io_error");
        const auto id = parseIdPage(id_, PageBytes);
        if (id.valid() && (id.type != ModuleType::Climate || id.hardware != 2 ||
                           (id.hasChip && id.chip != chip_))) return finish("conflict");
        return finish(id.status());
      }
    }
    ++phase_;
    return true;
  }

  void append(JsonAppender& json, uint64_t serial, uint32_t now) const {
    if (!done_ || phase_ || !result_ || serial != chip_ || now - started_ >= 15000) return;
    json += R"(,"eeprom":{"id":")";
    json += result_;
    json += '"';
    if (strcmp(result_, "io_error")) {
      json += R"(,"a_header":")";
      json += empty_[0] ? "blank" : "present";
      json += R"(","b_header":")";
      json += empty_[1] ? "blank" : "present";
      json += '"';
    }
    json += '}';
  }

 private:
  uint64_t chip_ = 0;
  uint32_t started_ = 0;
  const char* result_ = nullptr;
  uint8_t phase_ = 0, id_[founderModules::PageBytes] = {};
  bool done_ = false, empty_[2] = {};
  bool finish(const char* result) {
    result_ = result;
    phase_ = 0;
    done_ = true;
    return true;
  }
};
}  // namespace founderDevices
