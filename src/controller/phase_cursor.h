#pragma once

#include <ArduinoJson.h>
class Preferences;

namespace founderPhases {
void begin(Preferences& storage, bool available);
void operating(bool running);
void appendRecord(JsonObject target);
void append(JsonObject target);
enum class Result { Saved, Invalid, Storage };
Result change(Preferences& storage, JsonObjectConst request);
}  // namespace founderPhases
