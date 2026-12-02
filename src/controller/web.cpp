#include "controller/web.h"

#include <WebServer.h>
#include <esp_timer.h>

#include "controller/app.h"
#include "controller/equipment.h"
#include "controller/event_log.h"
#include "controller/history.h"
#include "controller/page.h"
#include "controller/profile_bindings.h"
#include "controller/virtual_sensors.h"
#include "modules/wifi_web.h"
namespace founderWeb {
static WebServer server(80);
using founderApp::HistoryRoute;

static bool hasJsonMediaType() {
  const String header = server.header("Content-Type");
  const char* value = header.c_str();
  if (!value) return false;
  while (*value == ' ' || *value == '\t') ++value;
  constexpr char mediaType[] = "application/json";
  for (size_t i = 0; i < sizeof(mediaType) - 1; ++i) {
    char c = *value;
    if (c >= 'A' && c <= 'Z') c += 'a' - 'A';
    if (c != mediaType[i]) return false;
    ++value;
  }
  while (*value == ' ' || *value == '\t') ++value;
  return *value == '\0' || *value == ';';
}

template<class Build>
static founderApp::HttpResponseSample sendTimedJson(Build build, const char* unavailableBody = nullptr) {
  String output;
  const uint32_t buildStart = esp_timer_get_time();
  const unsigned status = build(output);
  const uint32_t buildUs = uint32_t(esp_timer_get_time()) - buildStart;
  const bool sendUnavailableBody = status == 503 && unavailableBody &&
                                   (!output.length() || output == unavailableBody);
  const uint32_t bytes = sendUnavailableBody ? strlen(unavailableBody) : output.length();
  if (sendUnavailableBody) output = static_cast<const char*>(nullptr);
  server.sendHeader("Cache-Control", "no-store");
  const uint32_t sendStart = esp_timer_get_time();
  if (sendUnavailableBody) server.send_P(status, "application/json", unavailableBody);
  else server.send(status, "application/json", output);
  const uint32_t sendUs = uint32_t(esp_timer_get_time()) - sendStart;
  return {status, bytes, buildUs, sendUs};
}

template<class Build>
static void sendHistory(HistoryRoute route, Build build) {
  founderApp::recordHistoryHttp(route, sendTimedJson(build, founderHistory::HistoryMemoryError));
}

static void sendHistoryTier(HistoryRoute route, int (*build)(const String&, const String&, String&)) {
  const String source = server.arg("source"), signal = server.arg("signal");
  sendHistory(route, [&](String& output) { return build(source, signal, output); });
}
void begin() {
  wifiWeb_register(server);
  server.on("/", HTTP_GET, []() {
    if (wifiWeb_setupRequest(server)) {
      wifiWeb_page(server);
    } else {
      server.send_P(200, "text/html; charset=utf-8", FOUNDER_PAGE);
    }
  });
  auto status = []() {
    founderApp::recordStatusHttp(sendTimedJson([](String& output) {
      output = founderApp::status();
      return output.length() ? 200 : 503;
    }, founderApp::StatusMemoryError));
  };
  server.on("/api/v1/history", HTTP_GET, []() {
    sendHistory(HistoryRoute::Live, founderHistory::liveJson);
  });
  server.on("/api/v1/history/daily", HTTP_GET, []() {
    sendHistoryTier(HistoryRoute::Daily, founderHistory::dailyJson);
  });
  server.on("/api/v1/history/weekly", HTTP_GET, []() {
    sendHistoryTier(HistoryRoute::Weekly, founderHistory::weeklyJson);
  });
  server.on("/api/v1/history/monthly", HTTP_GET, []() {
    sendHistoryTier(HistoryRoute::Monthly, founderHistory::monthlyJson);
  });
  server.on("/api/v1/history/summary", HTTP_GET, []() {
    const String source = server.arg("source"), signal = server.arg("signal");
    const String minutes = server.arg("minutes"), lower = server.arg("lower"), upper = server.arg("upper");
    const String lightThreshold = server.arg("light_threshold_lux"), spikeDelta = server.arg("spike_delta");
    sendHistory(HistoryRoute::Summary, [&](String& output) {
      return founderHistory::summaryJson(source, signal, minutes, lower, upper, output, lightThreshold, spikeDelta);
    });
  });
  server.on("/api/v1/configuration", HTTP_GET, []() {
    String output;
    server.sendHeader("Cache-Control", "no-store");
    if (founderEquipment::backup(output)) {
      server.send(200, "application/json", output);
    } else {
      server.send_P(503, "application/json", R"({"ok":false,"message":"Configuration unavailable"})");
    }
  });
  server.on("/api/v1/virtual-sensors/configuration", HTTP_GET, []() {
    server.sendHeader("Cache-Control", "no-store");
    if (wifiWeb_setupRequest(server)) {
      server.send(403, "application/json", "{\"ok\":false,\"message\":\"Setup network\"}");
      return;
    }
    String output;
    if (founderVirtualSensors::backup(output)) {
      server.send(200, "application/json", output);
    } else {
      server.send_P(503, "application/json", R"({"ok":false,"message":"Configuration unavailable"})");
    }
  });
  server.on("/api/v1/events", HTTP_GET, []() {
    String output;
    const bool ok = founderEvents::snapshot(output);
    server.sendHeader("Cache-Control", "no-store");
    if (ok) {
      server.send(200, "application/json", output);
    } else {
      server.send_P(503, "application/json", R"({"message":"Event log unavailable"})");
    }
  });
  server.on("/api/v1/signals", HTTP_GET, []() {
    String output;
    const bool ok = founderApp::signalsStatus(output);
    server.sendHeader("Cache-Control", "no-store");
    if (ok) {
      server.send(200, "application/json", output);
    } else {
      server.send_P(503, "application/json", R"({"message":"Signal snapshot unavailable"})");
    }
  });
  server.on("/api/v1/automation/preview", HTTP_GET, []() {
    server.sendHeader("Cache-Control", "no-store");
    if (wifiWeb_setupRequest(server)) {
      server.send(403, "application/json", "{\"message\":\"Setup network\"}");
      return;
    }
    const auto slot = server.arg("slot");
    if (slot.length() != 1 || slot[0] < '0' || unsigned(slot[0] - '0') >= founderEquipment::LocalDeviceCount) {
      server.send(400, "application/json", "{\"message\":\"Invalid equipment slot\"}");
      return;
    }
    String output;
    const int code = founderEquipment::previewAutomation(unsigned(slot[0] - '0'), output);
    if (code != 503 && output.length()) server.send(code, "application/json", output);
    else server.send_P(503, "application/json", R"({"message":"Automation preview unavailable"})");
  });
  server.on("/api/v1/automation/preview", HTTP_POST, []() {
    server.sendHeader("Cache-Control", "no-store");
    if (wifiWeb_setupRequest(server)) {
      server.send(403, "application/json", "{\"message\":\"Setup network\"}");
      return;
    }
    if (!hasJsonMediaType()) {
      server.send(415, "application/json", "{\"message\":\"Use application/json\"}");
      return;
    }
    String output;
    const int code = founderEquipment::previewAutomationDraft(server.arg("plain"), output);
    if (output.length()) server.send(code, "application/json", output);
    else server.send_P(503, "application/json", R"({"message":"Automation preview unavailable"})");
  });
  server.on("/api/v1/profiles/bindings/preview", HTTP_POST, []() {
    server.sendHeader("Cache-Control", "no-store");
    if (wifiWeb_setupRequest(server)) {
      server.send(403, "application/json", "{\"message\":\"Setup network\"}");
      return;
    }
    if (!hasJsonMediaType()) {
      server.send(415, "application/json", "{\"message\":\"Use application/json\"}");
      return;
    }
    String output;
    const int code = founderProfile::previewBindings(server.arg("plain"), output);
    if (output.length()) server.send(code, "application/json", output);
    else server.send_P(503, "application/json", R"({"message":"Profile binding preview unavailable"})");
  });
  server.on("/api/v1/profiles/import/preview", HTTP_POST, []() {
    server.sendHeader("Cache-Control", "no-store");
    if (wifiWeb_setupRequest(server)) {
      server.send(403, "application/json", "{\"message\":\"Setup network\"}");
      return;
    }
    if (!hasJsonMediaType()) {
      server.send(415, "application/json", "{\"message\":\"Use application/json\"}");
      return;
    }
    String output;
    const int code = founderProfile::previewImport(server.arg("plain"), output);
    if (output.length()) server.send(code, "application/json", output);
    else server.send_P(503, "application/json", R"({"message":"Profile preview unavailable"})");
  });
  server.on("/api/v1/status", HTTP_GET, status);
  server.on("/api/status", HTTP_GET, status);
  server.on("/api/v1/control", HTTP_POST, []() {
    if (wifiWeb_setupRequest(server)) {
      server.send(403, "application/json",
                  "{\"ok\":false,\"message\":\"Setup network: controls disabled\"}");
      return;
    }
    if (!hasJsonMediaType()) {
      server.send(415, "application/json", "{\"ok\":false,\"message\":\"Use application/json\"}");
      return;
    }
    String response;
    bool ok = founderApp::command(server.arg("plain"), response);
    server.send(ok ? 200 : 400, "application/json", response);
  });
  server.onNotFound([]() {
    if (wifiWeb_setupRequest(server) && server.method() == HTTP_GET) {
      wifiWeb_page(server);
    } else {
      server.send(404, "text/plain", "Not found");
    }
  });
  server.begin();
}
void loop() {
  server.handleClient();
}
}  // namespace founderWeb
