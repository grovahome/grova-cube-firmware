#pragma once

#include <ArduinoJson.h>
#include <stdint.h>
#include <string.h>

#include "controller/devices.h"

class Preferences;

// Display-only corrections. Keep this lookup outside readInstance, the
// signal registry, history and the control path.
namespace founderOffsets {
constexpr unsigned Capacity = 8;
enum class Channel : uint8_t { Empty, Temperature, Humidity };
struct Entry {
  char source[20];
  char serial[13];
  Channel channel;
  uint8_t reserved[2];
  int32_t milli;
};
struct Table {
  uint32_t version = 1, revision = 0;
  Entry entries[Capacity]{};
  uint32_t checksum = 0;
};
static_assert(sizeof(Entry) == 40 && sizeof(Table) == 332, "Change the storage version when changing layout");
struct Registry {
  Table table;
  bool ready = true;
};
inline Registry& registry() {
  static Registry data;
  return data;
}
inline Channel channelFor(SignalId id) {
  return id == SIGNAL_CLIMATE_TEMPERATURE_C ? Channel::Temperature :
         id == SIGNAL_CLIMATE_HUMIDITY_PCT ? Channel::Humidity : Channel::Empty;
}
inline bool inRange(Channel channel, float value) {
  return channel == Channel::Temperature ? value >= -40 && value <= 85 :
         channel == Channel::Humidity && value >= 0 && value <= 100;
}
inline const Entry* lookup(const char* source, const char* serial, SignalId signal) {
  const auto channel = channelFor(signal);
  const auto& data = registry();
  if (!data.ready || channel == Channel::Empty) return nullptr;
  for (const auto& entry : data.table.entries) {
    if (entry.channel == channel && !strcmp(entry.source, source) && !strcmp(entry.serial, serial)) return &entry;
  }
  return nullptr;
}
void begin(Preferences& storage, bool available);
enum class Result { Saved, Invalid, Storage };
Result change(Preferences& storage, JsonObjectConst request, bool reset);
}  // namespace founderOffsets
