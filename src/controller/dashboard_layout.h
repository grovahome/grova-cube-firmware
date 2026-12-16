#pragma once

#include <Arduino.h>
#include <ArduinoJson.h>

class Preferences;

namespace founderDashboard {
constexpr size_t MaxLayoutBytes = 8192;
constexpr char Unavailable[] = R"({"error":"DASHBOARD_LAYOUT_UNAVAILABLE","message":"Dashboard layout unavailable"})";
struct Error {
  const char* code;
  const char* message;
};
int snapshot(Preferences& preferences, bool storageReady, String& output);
const Error* save(Preferences& preferences, bool storageReady, JsonVariantConst layout,
                  JsonVariantConst expectedRevision, bool validateOnly = false, size_t* recordBytes = nullptr);
const Error* reset(Preferences& preferences, bool storageReady, JsonVariantConst expectedRevision);
}
