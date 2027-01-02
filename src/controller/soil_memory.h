#pragma once

#include <Wire.h>

#include "controller/module_eeprom.h"
#include "modules/json_append.h"

namespace founderModules {
// Caller owns a single verified multiplexer scope. Only the word address is
// queued before the repeated START. The ID page is never accessed at A10=1.
inline bool readModulePage(uint8_t address, uint16_t at, uint8_t* dest, uint8_t count = PageBytes) {
  if (!dest || !count || count > PageBytes) return false;
  if (address == 0x5C) {
    if (at || count != PageBytes) return false;
  } else if (address != 0x54 || size_t(at) + count > 2 * SlotBytes) return false;
  Wire.beginTransmission(address);
  if (Wire.write(uint8_t(at >> 8)) != 1 || Wire.write(uint8_t(at)) != 1) {
    Wire.endTransmission();
    return false;
  }
  if (Wire.endTransmission(false) != 0 || Wire.requestFrom(address, count) != count) return false;
  for (unsigned i = 0; i < count; ++i) {
    const int value = Wire.read();
    if (value < 0) return false;
    dest[i] = uint8_t(value);
  }
  return true;
}

struct SoilMemory {
  static constexpr uint32_t RefreshMs = 5000, ExpireMs = 15000;
  IdPage id{};
  Slot selected{};
  SlotState a = SlotState::Unread, b = SlotState::Unread;
  uint32_t at = 0;
  bool checked = false, failed = false;

  bool sameId(const IdPage& other) const {
    return other.state == id.state && other.serial == id.serial && other.checksum == id.checksum;
  }
  const char* state(bool duplicate, uint32_t now) const {
    if (!checked) return "reading";
    if (failed || now - at >= ExpireMs) return "io_error";
    if (id.state == IdPage::State::Blank)
      return a == SlotState::Blank && b == SlotState::Blank ? "blank" : "conflict";
    if (id.state == IdPage::State::UnsupportedVersion) return "unsupported";
    if (!id.valid()) return "invalid";
    if (duplicate || id.type != ModuleType::Soil ||
        selected.state == SlotState::IdentityConflict ||
        selected.state == SlotState::GenerationConflict) return "conflict";
    if (id.hardware != 2 || selected.state == SlotState::UnsupportedField ||
        selected.state == SlotState::UnsupportedVersion) return "unsupported";
    if (selected.state == SlotState::Blank) return "empty";
    if (!selected.valid()) return "invalid";
    if (!selected.record.hasProfile) return "empty";
    if (selected.profileCount > 1 && !selected.record.profile.factory) return "multiple";
    return "valid";
  }

  static void profileJson(JsonAppender& j, const SoilProfile& p) {
    j += R"(,"profile":{"substrate":")";
    // validName has already rejected control characters and invalid UTF-8.
    for (const char* s = p.substrate; *s; ++s) {
      if (*s == '"' || *s == '\\') j += '\\';
      j += *s;
    }
    j += R"(","revision":)";
    j += p.revision;
    j += R"(,"factory":)";
    j += p.factory ? "true" : "false";
    j += R"(,"mask":)";
    j += unsigned(p.mask);
    for (unsigned field = 0; field < 3; ++field) {
      j += field == 0 ? R"(,"dry":[)" : field == 1 ? R"(,"wet":[)" : R"(,"capdac":[)";
      for (unsigned i = 0; i < 4; ++i) {
        if (i) j += ',';
        if (!(p.mask & (1u << i))) j += "null";
        else if (field == 2) j += unsigned(p.capdac[i]);
        else {
          char text[24];
          snprintf(text, sizeof(text), "%.9g", double(field ? p.wet[i] : p.dry[i]));
          j += text;
        }
      }
      j += ']';
    }
    j += '}';
  }

  void append(JsonAppender& j, bool duplicate, uint32_t now) const {
    const char* status = state(duplicate, now);
    j += R"(,"eeprom":{"state":")";
    j += status;
    j += R"(","id":")";
    j += id.status();
    Slot report;
    report.state = a;
    j += R"(","a":")";
    j += report.status();
    report.state = b;
    j += R"(","b":")";
    j += report.status();
    j += '"';
    if (id.valid() && now - at < ExpireMs) {
      char value[17];
      snprintf(value, sizeof(value), "%016llX", static_cast<unsigned long long>(id.serial));
      j += R"(,"serial":")";
      j += value;
      j += R"(","hardware":)";
      j += unsigned(id.hardware);
      if (selected.valid()) {
        j += R"(,"generation":)";
        j += selected.record.generation;
        if (selected.recovered) j += R"(,"recovered":true)";
      }
      if (!strcmp(status, "valid")) profileJson(j, selected.record.profile);
    }
    j += '}';
  }
};

// All ports share one buffer. A record is published only after both slots
// have been checked and a second full ID read matches the initial bytes.
class SoilReader {
 public:
  enum class Result { Pending, Complete, Failure, Changed };
  int lane = -1;
  void start(unsigned channel, uint32_t now) {
    lane = int(channel);
    started_ = now;
    step_ = 0;
    next_ = SoilMemory{};
    offset_ = 0;
    needed_ = PageBytes;
  }
  Result read(SoilMemory& current, uint32_t now) {
    if (now - started_ >= SoilMemory::ExpireMs) return Result::Failure;
    if (!step_) {
      if (!readModulePage(0x5C, 0, initial_)) return Result::Failure;
      next_.id = parseIdPage(initial_, PageBytes);
      if (current.checked && !current.failed && !current.sameId(next_.id)) return Result::Changed;
      ++step_;
      return Result::Pending;
    }
    if (step_ == 3) {
      if (!readModulePage(0x5C, 0, data_)) return Result::Failure;
      if (memcmp(initial_, data_, PageBytes)) return Result::Changed;
      next_.checked = true;
      next_.at = now;
      current = next_;
      return Result::Complete;
    }
    const uint16_t address = uint16_t((step_ == 2 ? SlotBytes : 0) + offset_);
    const uint8_t count = uint8_t(needed_ - offset_ < PageBytes ? needed_ - offset_ : PageBytes);
    if (!readModulePage(0x54, address, data_ + offset_, count)) return Result::Failure;
    offset_ += count;
    if (offset_ == PageBytes) needed_ = slotReadSize(data_, offset_);
    if (offset_ < needed_) return Result::Pending;
    const Slot decoded = parseSlot(data_, offset_, next_.id);
    if (step_ == 1) {
      next_.a = decoded.state;
      next_.selected = decoded;
    } else {
      next_.b = decoded.state;
      next_.selected = chooseSlot(next_.selected, decoded);
    }
    ++step_;
    offset_ = 0;
    needed_ = PageBytes;
    return Result::Pending;
  }

 private:
  SoilMemory next_{};
  uint32_t started_ = 0;
  uint8_t step_ = 0, initial_[PageBytes];
  size_t offset_ = 0, needed_ = PageBytes;
  uint8_t data_[SlotBytes];
};
}  // namespace founderModules
