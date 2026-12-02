#pragma once
#include <Arduino.h>
#include <ArduinoJson.h>

#include "modules/climate_math.h"
namespace founderApp {
void bootSafetyBegin(const char* resetReason);
void settingsBegin();
void finishBootAcceptance();
void loop();
enum class LoopStage { WifiOta, Sensors, Clock, DisplayInput, Web, Serial, Mqtt, Control, Count };
void recordLoopStage(LoopStage stage, uint32_t durationUs);
void recordLoopDuration(uint32_t durationUs, LoopStage slowestStage, uint32_t stageUs);
void recordOledFrame(uint32_t renderUs, uint32_t flushUs, bool flushOk);
enum class HistoryRoute { Live, Daily, Weekly, Monthly, Summary, Count };
void recordHistoryHttp(HistoryRoute route, unsigned status, uint32_t bytes,
                       uint32_t buildUs, uint32_t sendUs);
String status();
bool signalsStatus(String& output);
bool command(const String& body, String& response, bool remote = false);
const char* deviceId();
bool setRest(bool enabled);
bool hasFault();
grovaClimate::AirValues climatePreviewValues();
}  // namespace founderApp
