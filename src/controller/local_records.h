#pragma once

#include <ArduinoJson.h>

namespace founderStorage {
// Compare only durable state across boots. An absent record is [0, 0].
// Never substitute that pair for a present but unreadable record.
template<class Record>
void appendRecord(JsonObject target, const char* name, bool ready, const Record& saved) {
  if (!ready) {
    target[name] = nullptr;
    return;
  }
  auto pair = target[name].to<JsonArray>();
  pair.add(saved.revision);
  pair.add(saved.checksum);
}
}  // namespace founderStorage
