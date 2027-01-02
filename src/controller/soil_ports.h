#pragma once

#include <Wire.h>

#include "controller/automation_policy.h"
#include "controller/fdc1004.h"
#include "controller/i2c_bus.h"
#include "controller/sensor_catalog.h"
#include "controller/soil_memory.h"
#include "modules/json_append.h"

namespace founderDevices {
// The FDC and its EEPROM share an isolated port. Raw values remain
// available even if the calibration record is unreadable.
class SoilPorts {
 public:
  // Called on a successful inventory of the built-in addresses. Check the
  // three additional addresses on separate turns, before resuming any port.
  void checkRoot() { rootIndex_ = 0; }
  bool moduleBusReady() const {
    return rootIndex_ == Count && founderBus::hasMux() && !active_ && reader_.lane < 0;
  }
  void invalidate() {
    rootIndex_ = Blocked;
    reader_.lane = -1;
    active_ = yield_ = false;
    for (auto& port : ports_) port = Port{};
  }

  // Discover in otherwise idle turns. While a sweep is in flight, give it
  // alternate turns too so eight modules don't all wait on each other
  // with a conversion pending. The other drivers always keep their turn.
  bool serviceSweep() {
    if (!active_) return false;
    if (yield_) {
      yield_ = false;
      return false;
    }
    if (!ports_[cursor_].chip.due(millis())) return false;
    poll(true);
    return true;
  }

  // At most one scope and one probe or register transaction per turn.
  // Never send EEPROM data.
  void poll(bool reserved = false) {
    if (rootIndex_ == Blocked) return;
    if (!founderBus::hasMux()) return invalidate();
    if (rootIndex_ < Count) {
      founderBus::Scope root;
      if (!root || founderBus::probeAddress(address(rootIndex_)) != founderBus::ProbeResult::Absent)
        return invalidate();
      ++rootIndex_;
      yield_ = active_;
      return;
    }
    const uint32_t now = millis();
    // Use only otherwise idle turns for metadata, never a reserved
    // conversion turn. A full slot cannot monopolise the bus.
    if (!reserved) {
      memoryTurn_ = !memoryTurn_;
      if (memoryTurn_ && pollMemory(now)) return;
    }
    for (unsigned n = 0; n < catalog::ChannelCount; ++n) {
      const unsigned lane = cursor_;
      auto& p = ports_[lane];
      if (active_ && !p.chip.due(now)) return;
      cursor_ = (lane + 1) % catalog::ChannelCount;
      if ((p.retry && now - p.failedAt < 1500) || !p.chip.due(now)) continue;
      founderBus::Scope bus(lane);
      if (!bus) return invalidate();
      if (p.probe < Count) {
        if (founderBus::probeAddress(address(p.probe)) != founderBus::ProbeResult::Present) {
          cancel(lane);
          p = Port{};
          p.retry = true;
          p.failedAt = now;
        } else {
          p.retry = false;
          ++p.probe;
        }
      } else if (!active_ && p.probe == Count && p.memory.checked && !p.memory.failed) {
        // Catch replacements between full metadata reads before starting
        // another sweep. Never carry samples across an observed ID change.
        uint8_t bytes[founderModules::PageBytes];
        if (!founderModules::readModulePage(0x5C, 0, bytes))
          memoryFailure(lane, now);
        else if (!p.memory.sameId(founderModules::parseIdPage(bytes, sizeof(bytes)))) {
          changed(lane);
          return;
        }
        ++p.probe;
      } else {
        // Recheck the address tuple and both TI ID registers every sweep.
        p.chip.step(Wire, now);
        if (p.chip.identified()) {
          if (!p.instance) p.instance = nextInstance();
        } else if (p.instance) {
          cancel(lane);
          p.memory = {};
          p.instance = 0;
        }
        active_ = yield_ = !p.chip.startsSweep();
        if (active_) cursor_ = lane;
        else p.probe = 0;
      }
      return;
    }
  }

  void append(JsonAppender& json, uint32_t now) const {
    if (!founderBus::hasMux()) return;
    bool comma = false;
    for (unsigned lane = 0; lane < catalog::ChannelCount; ++lane) {
      const auto& port = ports_[lane];
      const auto& chip = port.chip;
      if (!chip.identified()) continue;
      json += comma ? "," : ",\"soil\":[";
      comma = true;
      const auto& oldest = chip.zone(0);
      const bool stale = oldest.acquired && now - oldest.sampled >= founderAutomation::InputMaxAgeMs;
      json += "{\"channel\":";
      json += lane;
      json += ",\"instance\":";
      json += port.instance;
      json += ",\"sample_ms\":";
      if (oldest.acquired) json += oldest.sampled;
      else json += "null";
      port.memory.append(json, duplicate(port), now);
      json += ",\"status\":\"";
      json += stale ? "stale" : chip.status();
      json += "\",\"zones\":[";
      for (unsigned i = 0; i < 4; ++i) {
        const auto& z = chip.zone(i);
        if (i) json += ',';
        json += "{\"zone\":";
        json += i + 1;
        json += ",\"capdac\":";
        json += unsigned(z.capdac);
        json += ",\"pf\":";
        if (z.valid && !stale) json.fixed<3>(z.pf);
        else json += "null";
        json += ",\"age_ms\":";
        if (z.acquired) json += uint32_t(now - z.sampled);
        else json += "null";
        json += '}';
      }
      json += "]}";
    }
    if (comma) json += ']';
  }

 private:
  static constexpr uint8_t Count = 3, Blocked = 0xFF;
  static uint8_t address(uint8_t index) {
    constexpr uint8_t addresses[Count] = {0x50, 0x54, 0x5C};
    return addresses[index];
  }
  struct Port {
    founderModules::Fdc1004 chip;
    founderModules::SoilMemory memory;
    // A failed EEPROM read is not evidence that a duplicate ID left.
    uint64_t lastSerial = 0;
    uint32_t instance = 0;
    uint32_t failedAt = 0;
    uint8_t probe = 0;
    bool retry = false;
  };
  uint32_t nextInstance() {
    if (!++instance_) ++instance_;
    return instance_;
  }
  bool duplicate(const Port& port) const {
    if (!port.memory.id.valid()) return false;
    for (const auto& other : ports_)
      if (&other != &port && other.lastSerial == port.memory.id.serial) return true;
    return false;
  }
  void cancel(unsigned lane) {
    if (reader_.lane == int(lane)) reader_.lane = -1;
  }
  void changed(unsigned lane) {
    cancel(lane);
    if (active_ && cursor_ == lane) active_ = yield_ = false;
    ports_[lane] = Port{};
  }
  void memoryFailure(unsigned lane, uint32_t now) {
    cancel(lane);
    auto& p = ports_[lane];
    p.instance = nextInstance();
    p.memory = {};
    p.memory.failed = p.memory.checked = true;
    p.memory.at = now;
  }
  bool pollMemory(uint32_t now) {
    using namespace founderModules;
    if (reader_.lane < 0) {
      for (unsigned n = 0; n < catalog::ChannelCount; ++n) {
        const unsigned lane = nextMemory_;
        nextMemory_ = (lane + 1) % catalog::ChannelCount;
        auto& p = ports_[lane];
        if (!p.chip.identified()) continue;
        if (p.memory.checked && now - p.memory.at < SoilMemory::RefreshMs) continue;
        reader_.start(lane, now);
        break;
      }
    }
    if (reader_.lane < 0) return false;
    const unsigned lane = unsigned(reader_.lane);
    auto& p = ports_[lane];
    const auto checksum = p.memory.selected.checksum;
    const bool changedAfterGap = p.memory.checked && now - p.memory.at >= SoilMemory::ExpireMs;
    const bool previous = p.memory.checked;
    SoilReader::Result result;
    {
      founderBus::Scope bus(lane);
      if (!bus) {
        invalidate();
        return true;
      }
      result = reader_.read(p.memory, now);
    }
    if (result == SoilReader::Result::Changed) changed(lane);
    if (result == SoilReader::Result::Failure) memoryFailure(lane, now);
    if (result == SoilReader::Result::Complete) {
      if (changedAfterGap || (previous && checksum != p.memory.selected.checksum)) p.instance = nextInstance();
      p.lastSerial = p.memory.id.serial;
      reader_.lane = -1;
    }
    return true;
  }
  Port ports_[catalog::ChannelCount]{};
  founderModules::SoilReader reader_;
  uint32_t instance_ = 0;
  uint8_t nextMemory_ = 0;
  bool memoryTurn_ = false;
  uint8_t rootIndex_ = Blocked, cursor_ = 0;
  bool active_ = false, yield_ = false;
};
}  // namespace founderDevices
