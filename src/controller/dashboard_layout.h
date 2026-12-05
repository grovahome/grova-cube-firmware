#pragma once

#include <Arduino.h>
#include <ArduinoJson.h>

class Preferences;

namespace founderDashboard {
constexpr size_t MaxLayoutBytes = 8192;
constexpr char Unavailable[] = R"({"error":"DASHBOARD_LAYOUT_UNAVAILABLE","message":"Dashboard layout unavailable"})";
int snapshot(Preferences& preferences, bool storageReady, String& output);
const char* save(Preferences& preferences, bool storageReady, JsonVariantConst layout,
                 JsonVariantConst expectedRevision);
const char* reset(Preferences& preferences, bool storageReady, JsonVariantConst expectedRevision);
}
