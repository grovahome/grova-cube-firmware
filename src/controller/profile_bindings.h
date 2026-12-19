#pragma once

#include <Arduino.h>
#include <ArduinoJson.h>

namespace founderProfile {
constexpr size_t MaxProfileBytes = 12 * 1024;
constexpr size_t MaxImportBytes = 14 * 1024;
constexpr char BindingsUnavailable[] =
    R"({"message":"Profile binding preview unavailable","error":"PROFILE_PREVIEW_UNAVAILABLE"})";
constexpr char ImportUnavailable[] =
    R"({"message":"Profile preview unavailable","error":"PROFILE_PREVIEW_UNAVAILABLE"})";
int previewBindings(const String& body, String& output);
int previewImport(const String& body, String& output);
bool validPhasePlan(JsonArrayConst phases);
bool validPlanIdentity(JsonString id, JsonString version);
bool validZoneId(JsonString id);
}
