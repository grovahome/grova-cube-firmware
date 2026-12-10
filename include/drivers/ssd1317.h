#pragma once
#include <Adafruit_GFX.h>
#include <Arduino.h>
#include <Wire.h>
#include <cstring>

#include "drivers/ssd1317_protocol.h"

// Values are stored in the two high bits of the existing OLED setting.
enum class GrovaOledProfile : uint16_t {
  Ssd1317 = 0x0000,
  Ssd1312 = 0x4000,
  Ssd1306 = 0x8000,
  Sh1107 = 0xC000,
};

inline unsigned oledMaxOffset(GrovaOledProfile profile) {
  switch (profile) {
    case GrovaOledProfile::Ssd1317: return 95;
    case GrovaOledProfile::Sh1107: return 127;
    default: return 63;
  }
}
// Graphics and controller transport are independent of the application and mux.
// The caller owns its bus scope. Never reinitialize Wire from this driver.
class GrovaSSD1317 : public GFXcanvas1 {
 public:
  explicit GrovaSSD1317(TwoWire& bus = Wire) : GFXcanvas1(128, 64), bus_(bus) {}
  static constexpr unsigned PowerOnDelayMs = 100;
  enum class Flush { Complete, Pending, Failed };
  bool begin(uint8_t address, uint8_t offset = 80, GrovaOledProfile profile = GrovaOledProfile::Ssd1317) {
    if (!prepare(address, offset, profile) || !display()) return false;
    delay(PowerOnDelayMs);
    return setPower(true);
  }
  bool prepare(uint8_t address, uint8_t offset, GrovaOledProfile profile) {
    address_ = address;
    if (!getBuffer() || offset > oledMaxOffset(profile)) {
      return false;
    }
    profile_ = profile;
    validPages_ = 0;
    if (!initialize(offset)) {
      return false;
    }
    fillScreen(0);
    return true;
  }
  bool setPower(bool on) {
    const uint8_t instruction = on ? 0xAF : 0xAE;
    return command(&instruction, 1);
  }
  bool setContrast(unsigned level) {
    if (level > 2) return false;
    const unsigned defaults[] = {0x35, 0x7F, 0xCF, 0x4F};
    const unsigned original = defaults[static_cast<uint16_t>(profile_) >> 14];
    const uint8_t instructions[] = {0x81, uint8_t(original / (1U << (2 - level)))};
    return command(instructions, sizeof(instructions));
  }
  void clearDisplay() {
    fillScreen(0);
  }
  bool display() {
    return flush(16) == Flush::Complete;
  }
  Flush flush(unsigned pagesRemaining) {
    if (!getBuffer()) {
      return Flush::Failed;
    }
    const bool portrait = profile_ == GrovaOledProfile::Sh1107;
    const int pages = portrait ? 16 : 8;
    const int columns = portrait ? 64 : 128;
    const auto pageByte = portrait ? ssd1317::portraitPageByte : ssd1317::pageByte;
    for (int page = 0; page < pages; ++page) {
      uint8_t data[128];
      for (int x = 0; x < columns; ++x) data[x] = pageByte(getBuffer(), x, page);
      auto* previous = sent_ + page * columns;
      const uint16_t bit = uint16_t(1U << page);
      int start = 0;
      int end = columns;
      if (validPages_ & bit) {
        while (start < end && data[start] == previous[start]) ++start;
        if (start == end) continue;
        while (data[end - 1] == previous[end - 1]) --end;
      }
      if (!pagesRemaining) return Flush::Pending;
      const uint8_t position[] = {uint8_t(0xB0 | page), uint8_t(start & 0x0F),
                                  uint8_t(0x10 | (start >> 4))};
      if (!command(position, sizeof(position))) {
        validPages_ = 0;
        return Flush::Failed;
      }
      // Reserve one byte for the OLED control byte on each Wire transaction.
#if defined(I2C_BUFFER_LENGTH) && I2C_BUFFER_LENGTH >= 65
      constexpr int PayloadBytes = 64;
#else
      constexpr int PayloadBytes = 16;
#endif
      for (int x = start; x < end; x += PayloadBytes) {
        bus_.beginTransmission(address_);
        bus_.write(uint8_t(0x40));
        for (int i = 0; i < PayloadBytes && x + i < end; ++i) {
          bus_.write(data[x + i]);
        }
        if (bus_.endTransmission() != 0) {
          validPages_ = 0;
          return Flush::Failed;
        }
      }
      memcpy(previous, data, columns);
      validPages_ |= bit;
      --pagesRemaining;
    }
    return Flush::Complete;
  }

 private:
  TwoWire& bus_;
  uint8_t sent_[1024];
  uint16_t validPages_ = 0;
  uint8_t address_ = 0x3C;
  GrovaOledProfile profile_ = GrovaOledProfile::Ssd1317;

  bool initialize(uint8_t offset) {
    if (profile_ == GrovaOledProfile::Sh1107) {
      // SH1107 64x128 panel wiring, as used by the Adafruit OLED FeatherWing.
      const uint8_t commands[] = {0xAE, 0xD5, 0x51, 0x20, 0x81, 0x4F, 0xAD, 0x8A,
        0xA0, 0xC0, 0xDC, 0x00, 0xD3, offset, 0xD9, 0x22, 0xDB, 0x35, 0xA8, 0x3F,
        0xA4, 0xA6};
      return command(commands, sizeof(commands));
    }
    if (profile_ == GrovaOledProfile::Ssd1312) {
      // SSD1312 command table: COM page addressing, alternate SEG pin wiring
      // and internal charge pump at its lowest output (7.5 V).
      const uint8_t commands[] = {0xAE, 0xD5, 0x80, 0xA8, 0x3F, 0xD3, offset,
        0x40, 0x8D, 0x16, 0x20, 0x02, 0xA1, 0xC8, 0xDA, 0x10,
        0x81, 0x7F, 0xD9, 0x22, 0xDB, 0x30, 0xA4, 0xA6};
      return command(commands, sizeof(commands));
    }
    if (profile_ == GrovaOledProfile::Ssd1306) {
      // SSD1306 128x64, internal charge pump, page addressing for this transport.
      // Register settings follow Adafruit_SSD1306; SSD1317 keeps its own profile.
      const uint8_t commands[] = {0xAE, 0xD5, 0x80, 0xA8, 0x3F, 0xD3, offset,
        0x40, 0x8D, 0x14, 0x20, 0x02, 0xA1, 0xC8, 0xDA, 0x12,
        0x81, 0xCF, 0xD9, 0xF1, 0xDB, 0x40, 0xA4, 0xA6, 0x2E};
      return command(commands, sizeof(commands));
    }
    uint8_t commands[32];
    const size_t count = ssd1317::initCommands(commands, offset);
    return command(commands, count);
  }

  bool command(const uint8_t* bytes, size_t count) {
    bus_.beginTransmission(address_);
    bus_.write(uint8_t(0x00));
    for (size_t i = 0; i < count; ++i) {
      bus_.write(bytes[i]);
    }
    return bus_.endTransmission() == 0;
  }
};
