#include "controller/network.h"

#include <Preferences.h>
#include <PubSubClient.h>
#include <WiFi.h>
#include <esp_timer.h>

#include <cstring>

#include "controller/app.h"
#include "controller/json_response.h"
#include "controller/virtual_sensors.h"
#include "modules/wifi_ota.h"
namespace founderNetwork {
struct Config {
  uint32_t version = 1;
  uint16_t port = 1883;
  char host[129] = {}, user[65] = {}, password[129] = {};
};
static Config config;
static Preferences prefs;
static bool ready = false;
static bool configurationOk = false;
static WiFiClient transport;
static PubSubClient mqtt(transport);
static constexpr uint16_t FullPacketBufferBytes = 32768;
static constexpr unsigned MaxCommandPayloadBytes = 4096;
static constexpr unsigned MaxCommandAckBytes = 2048;
static constexpr uint32_t RetryIntervalMs = 30000;
static String base;
static uint32_t lastAttempt = 0, lastTelemetry = 0;
static bool connectAttempted = false;
static uint32_t lastConnectMs = 0, maxConnectMs = 0;
static uint32_t sessionSetupFailures = 0;
static uint32_t commandAckFailures = 0;
static uint32_t telemetryBuildFailures = 0, telemetryOversizeSkips = 0, telemetryPublishFailures = 0;
static bool serviced = false;
static uint32_t lastServiceUs = 0, maxServiceUs = 0;
static struct {
  bool measured = false, sendMeasured = false, hasSendPeak = false;
  uint32_t lastBuildUs = 0, maxBuildUs = 0;
  uint32_t lastSendUs = 0, maxSendUs = 0;
  uint32_t lastBytes = 0, maxBytes = 0;
} telemetryTiming;

static void countTelemetryFailure(uint32_t& count) {
  if (count != UINT32_MAX) ++count;
}

static void publishStatus() {
  const int64_t buildStart = esp_timer_get_time();
  const String payload = founderApp::status();
  String topic = base;
  const bool built = payload.length() && topic.length() == base.length() && topic.concat("/telemetry");
  auto& timing = telemetryTiming;
  timing.measured = true;
  timing.sendMeasured = false;
  timing.lastBuildUs = uint32_t(esp_timer_get_time() - buildStart);
  timing.lastBytes = payload.length();
  if (timing.lastBuildUs > timing.maxBuildUs) timing.maxBuildUs = timing.lastBuildUs;
  if (timing.lastBytes > timing.maxBytes) timing.maxBytes = timing.lastBytes;
  if (!built) {
    countTelemetryFailure(telemetryBuildFailures);
    return;
  }
  // PubSubClient reserves its maximum header plus two topic-length bytes.
  if (MQTT_MAX_HEADER_SIZE + 2 + topic.length() + payload.length() > mqtt.getBufferSize()) {
    countTelemetryFailure(telemetryOversizeSkips);
    return;
  }
  const int64_t sendStart = esp_timer_get_time();
  const bool sent = mqtt.publish(topic.c_str(), payload.c_str(), false);
  timing.sendMeasured = true;
  timing.hasSendPeak = true;
  timing.lastSendUs = uint32_t(esp_timer_get_time() - sendStart);
  if (timing.lastSendUs > timing.maxSendUs) timing.maxSendUs = timing.lastSendUs;
  if (!sent) {
    countTelemetryFailure(telemetryPublishFailures);
    transport.stop();
  }
}

static bool text(const char* value, size_t max) {
  if (!value || strlen(value) > max) {
    return false;
  }
  for (const char* c = value; *c; ++c) {
    if (uint8_t(*c) < 32) {
      return false;
    }
  }
  return true;
}
void begin() {
  ready = prefs.begin("founder-mqtt", false);
  configurationOk = ready;
  if (ready && prefs.isKey("config")) {
    Config saved;
    configurationOk = prefs.getBytesLength("config") == sizeof(saved) &&
        prefs.getBytes("config", &saved, sizeof(saved)) == sizeof(saved) && saved.version == 1 &&
        saved.port && saved.host[128] == 0 && saved.user[64] == 0 && saved.password[128] == 0 &&
        text(saved.host, 128) && text(saved.user, 64);
    if (configurationOk) config = saved;
  }
  base = "grova/v1/cubes/";
  base += founderApp::deviceId();
  mqtt.setServer(config.host, config.port);
  constexpr uint16_t SocketTimeoutSeconds = 1;
  mqtt.setSocketTimeout(SocketTimeoutSeconds);
  transport.setTimeout(SocketTimeoutSeconds);
  mqtt.setCallback([](char*, byte* bytes, unsigned length) {
    if (length > MaxCommandPayloadBytes || (length && memchr(bytes, 0, length))) return;
    String body;
    if (length && !body.concat(reinterpret_cast<const char*>(bytes), length)) return;
    String response;
    const bool accepted = founderApp::command(body, response, true);
    JsonDocument answer, request;
    if (deserializeJson(answer, response)) {
      answer.clear();
      answer["ok"] = accepted;
      answer["message"] = accepted ? "Command accepted" : "Command rejected";
    }
    if (!deserializeJson(request, body) && request["cmd_id"].is<const char*>()) {
      const auto id = request["cmd_id"].as<JsonString>();
      if (id.size() <= founderApp::CommandIdMaxBytes && strlen(id.c_str()) == id.size()) {
        answer["cmd_id"] = id;
      }
    }
    String payload, topic = base;
    if (topic.length() != base.length() || !topic.concat("/ack") ||
        !founderJson::writeBoundedObject(payload, answer, MaxCommandAckBytes)) {
      ++commandAckFailures;
      return;
    }
    if (!mqtt.publish(topic.c_str(), payload.c_str(), false)) {
      ++commandAckFailures;
      transport.stop();
    }
  });
}
bool configure(JsonObjectConst j) {
  if (!ready || !j["host"].is<const char*>() || !j["port"].is<unsigned>() ||
      !j["user"].is<const char*>() || !j["password"].is<const char*>()) {
    return false;
  }
  const char *host = j["host"], *user = j["user"], *password = j["password"];
  unsigned port = j["port"];
  if (!text(host, 128) || !text(user, 64) || !text(password, 128) || port < 1 || port > 65535) {
    return false;
  }
  Config next;
  next.port = port;
  strcpy(next.host, host);
  strcpy(next.user, user);
  strcpy(next.password, password);
  if (prefs.putBytes("config", &next, sizeof(next)) != sizeof(next)) {
    return false;
  }
  if (mqtt.connected()) {
    mqtt.publish((base + "/availability").c_str(), "offline", true);
  }
  mqtt.disconnect();
  config = next;
  configurationOk = true;
  mqtt.setServer(config.host, config.port);
  if (!*config.host && mqtt.getBufferSize() != MQTT_MAX_PACKET_SIZE) {
    mqtt.setBufferSize(MQTT_MAX_PACKET_SIZE);
  }
  lastAttempt = millis() - RetryIntervalMs;
  return true;
}
void loop() {
  if (!wifiOTA_isConnected() || wifiOTA_requiresSetup() || wifiOTA_isTesting()) {
    if (mqtt.connected()) {
      mqtt.disconnect();
    }
    return;
  }
  if (!mqtt.connected()) {
    if (!*config.host || uint32_t(millis()) - lastAttempt < RetryIntervalMs) {
      return;
    }
    lastAttempt = millis();
    if (mqtt.getBufferSize() != FullPacketBufferBytes && !mqtt.setBufferSize(FullPacketBufferBytes)) {
      return;
    }
    const uint32_t connectStarted = millis();
    const bool connected = mqtt.connect(founderApp::deviceId(), config.user, config.password,
                                        (base + "/availability").c_str(), 1, true, "offline");
    connectAttempted = true;
    const uint32_t connectFinished = millis();
    lastConnectMs = connectFinished - connectStarted;
    if (lastConnectMs > maxConnectMs) maxConnectMs = lastConnectMs;
    if (!connected) {
      // A blocking hostname lookup can take longer than the retry interval.
      lastAttempt = connectFinished;
      return;
    }
    if (!mqtt.subscribe((base + "/command").c_str(), 0) ||
        !mqtt.publish((base + "/availability").c_str(), "online", true)) {
      ++sessionSetupFailures;
      transport.stop();  // Leave the broker's offline Will armed.
      return;
    }
    lastTelemetry = millis() - 10000;
  }
  if (!mqtt.connected()) return;
  const int64_t serviceStarted = esp_timer_get_time();
  mqtt.loop();
  serviced = true;
  lastServiceUs = uint32_t(esp_timer_get_time() - serviceStarted);
  if (lastServiceUs > maxServiceUs) maxServiceUs = lastServiceUs;
  if (mqtt.connected() && millis() - lastTelemetry >= 10000) {
    lastTelemetry = millis();
    publishStatus();
    String virtualSignals;
    if (mqtt.connected() && founderVirtualSensors::telemetry(virtualSignals)) {
      mqtt.publish((base + "/virtual-signals").c_str(), virtualSignals.c_str(), false);
    }
  }
}
bool connected() {
  return mqtt.connected();
}
void appendConfig(JsonObject j) {
  j["host"] = config.host;
  j["port"] = config.port;
  j["user"] = config.user;
  j["configured"] = *config.host != 0;
  j["settings_ok"] = configurationOk;
  j["connected"] = connected();
  j["command_ack_failures"] = commandAckFailures;
  j["telemetry_build_failures"] = telemetryBuildFailures;
  j["telemetry_oversize_skips"] = telemetryOversizeSkips;
  j["telemetry_publish_failures"] = telemetryPublishFailures;
  if (telemetryTiming.measured) {
    auto timing = j["telemetry_timing"].to<JsonObject>();
    timing["last_build_us"] = telemetryTiming.lastBuildUs;
    timing["max_build_us"] = telemetryTiming.maxBuildUs;
    timing["last_bytes"] = telemetryTiming.lastBytes;
    timing["max_bytes"] = telemetryTiming.maxBytes;
    if (telemetryTiming.sendMeasured) timing["last_send_us"] = telemetryTiming.lastSendUs;
    if (telemetryTiming.hasSendPeak) timing["max_send_us"] = telemetryTiming.maxSendUs;
  }
  if (connectAttempted) {
    j["last_connect_ms"] = lastConnectMs;
    j["max_connect_ms"] = maxConnectMs;
    j["session_setup_failures"] = sessionSetupFailures;
  }
  if (serviced) {
    j["last_service_us"] = lastServiceUs;
    j["max_service_us"] = maxServiceUs;
  }
}
}  // namespace founderNetwork
