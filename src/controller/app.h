#pragma once
#include <Arduino.h>
#include "controller/access.h"
#include <ArduinoJson.h>

#include "controller/operation.h"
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
enum class HistoryRoute { Live, Daily, Weekly, Monthly, Summary, SensorSeries, System, Count };
enum class PreviewRoute { AutomationSaved, AutomationDraft, ProfileBindings, ProfileImport, ClimateScore, Restore, SensorRedundancy, HistoryRecipe, Pid, Count };
enum class SnapshotRoute { Events, Signals, EquipmentConfig, VirtualSensorConfig, DashboardLayout, MemoryBlocks, SensorDescriptors, Count };
struct HttpResponseSample {
  unsigned status;
  uint32_t bytes, buildUs, sendUs;
  bool sendFailed;
};
void recordHistoryHttp(HistoryRoute route, const HttpResponseSample& response);
void recordPreviewHttp(PreviewRoute route, const HttpResponseSample& response);
void recordSnapshotHttp(SnapshotRoute route, const HttpResponseSample& response);
int previewSensorRedundancy(const String& body, String& output);
int previewRestore(const String& body, String& output);
struct HttpWriteFailure {
  const char* reason;
  uint32_t requested, accepted;
  const char* phase;
};
void recordStatusHttp(const HttpResponseSample& response, const HttpWriteFailure& failure);
void recordControlHttp(const HttpResponseSample& response, bool usedFallback);
constexpr char StatusMemoryError[] = R"({"error":"STATUS_MEMORY"})";
// An empty result indicates failure to construct the status snapshot.
enum class StatusView { Local, Mqtt };
struct StatusBudget {
  explicit StatusBudget(size_t limit) : maxBytes(limit) {}
  size_t maxBytes;
  bool compact = false;
};
String status(StatusView view = StatusView::Local, StatusBudget* budget = nullptr);
bool signalsStatus(String& output);
int exactSignal(const String& source, const String& quantity, String& output);
int dashboardLayout(String& output);
constexpr size_t CommandIdMaxBytes = 47;
struct CommandReceipt {
  char id[CommandIdMaxBytes + 1] = {};
  bool hasId = false;
};
bool command(const String& body, String& response, bool remote = false,
             CommandReceipt* receipt = nullptr);
// Fence HTTP requests and panel reviews across intervening operation commands.
uint32_t operationGeneration();
bool canResume();
bool httpCommand(const String& body, String& response, uint32_t startedGeneration);
#ifdef GROVA_PAIRED_ACCESS
bool authorizedCommand(const String& body, String& response, bool remote, CommandReceipt* receipt,
                       uint32_t startedGeneration, founderAccess::Role role, bool& forbidden);
#endif
const char* deviceId();
const char* bootSession();
uint8_t activeFaultMask();
bool hasFault();
grovaClimate::AirValues climatePreviewValues();
}  // namespace founderApp
