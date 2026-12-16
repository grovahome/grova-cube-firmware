#pragma once
#include <Arduino.h>
#include <ArduinoJson.h>
class Preferences;
namespace founderAutomation { struct Config; struct Condition; }
namespace founderHistory {
constexpr char HistoryMemoryError[] = R"({"error":"HISTORY_MEMORY"})";
constexpr size_t MaxClimateScoreRequestBytes = 2048;
constexpr size_t MaxRecipeRequestBytes = 8192;
constexpr size_t MaxPidRequestBytes = 1024;
int pidPreviewJson(const String& body, String& output, const char* cubeId, const char* boot);
void begin();
void loadRetention(Preferences& storage, bool ready);
void appendRetention(JsonObject report);
bool retentionMatches(JsonVariantConst value);
bool validRetention(JsonVariantConst value);
bool saveRetention(Preferences& storage, JsonVariantConst value);
void loop();
void appendCaptureTiming(JsonDocument& status);
void appendStorageFootprint(JsonObject storage);
int liveJson(String& output, const char* cubeId = nullptr, const char* bootSession = nullptr);
int sensorSeriesJson(const String& source, const String& signal, const char* cubeId, const char* boot, String& output);
struct HistoricalReading {
  const char* reason = "no_capture";
  bool hasCapture = false, available = false;
  uint32_t captureUptime = 0, sampleAge = UINT32_MAX;
  float value = 0;
};
HistoricalReading measuredMedian(const char* source, const char* signal, uint32_t at, unsigned width);
enum class WindowMetric : uint8_t { Slope, Mean };
struct MeasuredWindow {
  const char* reason = "window_incomplete";
  unsigned samples = 0;
  uint32_t firstSample = 0, lastSample = 0;
  double value = NAN;
};
MeasuredWindow measuredWindow(const char* source, const char* signal, uint32_t at, unsigned minutes, WindowMetric metric);
HistoricalReading pastReading(const char* source, const char* signal, uint32_t targetUptime);
void appendAutomationReplay(JsonObject output, const founderAutomation::Config& config,
                            bool analog, unsigned minutes, const founderAutomation::Condition& condition,
                            unsigned rulePriority = 0, bool temperaturePreview = false);
int dailyJson(const String& source, const String& signal, String& output);
int monthlyJson(const String& source, const String& signal, String& output);
int weeklyJson(const String& source, const String& signal, String& output);
int summaryJson(const String& source, const String& signal, const String& minutes, const String& lower,
                const String& upper, String& output, const String& lightThreshold = "",
                const String& spikeDelta = "", const String& filterSamples = "",
                const char* cubeId = nullptr, const char* bootSession = nullptr);
int climateScoreJson(const String& body, String& output);
int recipeJson(const String& body, String& output, const char* cube, const char* boot);
}  // namespace founderHistory
