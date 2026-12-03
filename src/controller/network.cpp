#include "controller/network.h"

#include <Preferences.h>
#include <PubSubClient.h>
#include <WiFi.h>
#include <esp_timer.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <lwip/dns.h>
#include <lwip/sockets.h>
#include <lwip/tcpip.h>

#include <atomic>
#include <cerrno>
#include <cstring>

#include "controller/app.h"
#include "controller/json_response.h"
#include "controller/strict_json.h"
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

static void countFailure(uint32_t& count) {
  if (count != UINT32_MAX) ++count;
}

class BrokerTransport : public WiFiClient {
 public:
  // PubSubClient uses the prepared socket. If it closed before the
  // handshake, the library must not initiate a synchronous connection.
  int connect(IPAddress, uint16_t) override { return 0; }
  int connect(const char*, uint16_t) override { return 0; }

  void beginService() {
    serviceStarted = millis();
    servicing = true;
    timedOut = false;
    headerRead = false;
    packetHeader = -1;
  }

  bool finishService() {
    servicing = false;
    return timedOut;
  }

  int available() override {
    if (servicing && uint32_t(millis()) - serviceStarted >= ReceiveBudgetMs) {
      if (!timedOut) {
        timedOut = true;
        WiFiClient::stop();
      }
      return 0;
    }
    return WiFiClient::available();
  }

  int read() override {
    const int byte = WiFiClient::read();
    // PubSubClient 2.8 reads at most one packet per service pass and
    // reads its fixed header via the byte-at-a-time Client interface.
    if (servicing && !headerRead) {
      headerRead = true;
      packetHeader = byte;
    }
    return byte;
  }

  bool takeLivePublishHeader() {
    constexpr int PacketTypeMask = 0xf0, PublishType = 0x30, RetainFlag = 0x01;
    const int header = packetHeader;
    packetHeader = -1;
    return servicing && header >= 0 && (header & (PacketTypeMask | RetainFlag)) == PublishType;
  }

  size_t write(uint8_t byte) override {
    return write(&byte, 1);
  }

  size_t write(const uint8_t* bytes, size_t length) override {
    const int socket = fd();
    if (socket < 0) return 0;
    const uint32_t started = millis();
    size_t written = 0;
    while (written < length && uint32_t(millis()) - started < WriteBudgetMs) {
      const auto sent = lwip_send(socket, bytes + written, length - written, MSG_DONTWAIT);
      if (sent > 0) {
        written += size_t(sent);
      } else if (sent < 0 && (errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR)) {
        delay(1);
      } else {
        break;
      }
    }
    if (written != length) {
      if (shortWrites.load(std::memory_order_relaxed) != UINT32_MAX) {
        shortWrites.fetch_add(1, std::memory_order_relaxed);
      }
      WiFiClient::stop();
    }
    return written;
  }

  uint32_t failedWrites() const { return shortWrites.load(std::memory_order_relaxed); }

 private:
  static constexpr uint32_t ReceiveBudgetMs = 1000;
  static constexpr uint32_t WriteBudgetMs = 100;
  uint32_t serviceStarted = 0;
  std::atomic<uint32_t> shortWrites{0};
  bool servicing = false;
  bool timedOut = false;
  bool headerRead = false;
  int packetHeader = -1;
};
static BrokerTransport transport;
static PubSubClient mqtt(transport);
static constexpr uint16_t FullPacketBufferBytes = 32768;
static constexpr unsigned MaxCommandPayloadBytes = 4096;
static constexpr unsigned MaxCommandAckBytes = 2048;
static constexpr uint32_t RetryIntervalMs = 30000;
static constexpr uint16_t SocketTimeoutSeconds = 1;
static String base;
static uint32_t lastAttempt = 0, lastTelemetry = 0;
static struct {
  // The loop owns the request until it queues it. lwIP publishes the result
  // before the loop may read it or reuse the hostname storage.
  char host[sizeof(Config::host)] = {};
  uint32_t address = 0;
  std::atomic<bool> complete{false};
  bool pending = false, usable = false, measured = false;
  uint32_t started = 0, lastMs = 0, maxMs = 0, failures = 0;
} brokerLookup;
enum class DialPhase : uint8_t { Tcp, Handshake, Complete };
static struct {
  // The worker owns both transport and PubSubClient until completion.
  IPAddress address;
  uint16_t port = 0;
  char user[sizeof(Config::user)] = {}, password[sizeof(Config::password)] = {};
  std::atomic<DialPhase> phase{DialPhase::Complete};
  bool pending = false, usable = false, tcpSuccess = false, handshakeSuccess = false, measured = false;
  uint32_t tcpFinishedAt = 0, tcpMs = 0, handshakeMs = 0, lastMs = 0, maxMs = 0, failures = 0;
  uint32_t freeStackBytes = 0, minFreeStackBytes = UINT32_MAX;
} brokerDial;
static bool connectAttempted = false;
static uint32_t lastConnectMs = 0, maxConnectMs = 0;
static uint32_t sessionSetupFailures = 0;
static uint32_t commandAckFailures = 0;
static uint32_t commandFrameDrops = 0;
static uint32_t telemetryBuildFailures = 0, telemetryOversizeSkips = 0, telemetryPublishFailures = 0;
static bool serviced = false;
static uint32_t lastServiceUs = 0, maxServiceUs = 0;
static uint32_t receiveBudgetDisconnects = 0;
static struct {
  bool measured = false, sendMeasured = false, hasSendPeak = false;
  uint32_t lastBuildUs = 0, maxBuildUs = 0;
  uint32_t lastSendUs = 0, maxSendUs = 0;
  uint32_t lastBytes = 0, maxBytes = 0;
} telemetryTiming;

static void brokerAddressFound(const char*, const ip_addr_t* address, void*) {
  brokerLookup.address = address && IP_IS_V4(address) ? ip4_addr_get_u32(ip_2_ip4(address)) : 0;
  brokerLookup.complete.store(true, std::memory_order_release);
}

static void startBrokerLookup(void*) {
  ip_addr_t address;
  const err_t result = dns_gethostbyname_addrtype(brokerLookup.host, &address, brokerAddressFound,
                                                nullptr, LWIP_DNS_ADDRTYPE_IPV4);
  if (result != ERR_INPROGRESS) {
    brokerAddressFound(nullptr, result == ERR_OK ? &address : nullptr, nullptr);
  }
}

static bool resolveBrokerAddress(IPAddress& address) {
  const uint32_t now = millis();
  if (!brokerLookup.pending) {
    if (!*config.host || now - lastAttempt < RetryIntervalMs) return false;
    lastAttempt = brokerLookup.started = now;
    strcpy(brokerLookup.host, config.host);
    brokerLookup.complete.store(false, std::memory_order_relaxed);
    if (tcpip_try_callback(startBrokerLookup, nullptr) != ERR_OK) {
      countFailure(brokerLookup.failures);
      return false;
    }
    brokerLookup.pending = brokerLookup.usable = true;
  }
  if (!brokerLookup.complete.load(std::memory_order_acquire)) return false;

  brokerLookup.pending = false;
  if (!brokerLookup.usable) return false;
  lastAttempt = millis();
  brokerLookup.measured = true;
  brokerLookup.lastMs = lastAttempt - brokerLookup.started;
  if (brokerLookup.lastMs > brokerLookup.maxMs) brokerLookup.maxMs = brokerLookup.lastMs;
  if (brokerLookup.address == 0) {
    countFailure(brokerLookup.failures);
    return false;
  }
  address = IPAddress{brokerLookup.address};
  return true;
}

static void dialBroker(void*) {
  const uint32_t started = millis();
  brokerDial.tcpSuccess = transport.WiFiClient::connect(brokerDial.address, brokerDial.port,
                                                       SocketTimeoutSeconds * 1000) == 1;
  brokerDial.tcpFinishedAt = millis();
  brokerDial.tcpMs = brokerDial.tcpFinishedAt - started;
  brokerDial.handshakeSuccess = false;
  if (brokerDial.tcpSuccess) {
    brokerDial.phase.store(DialPhase::Handshake, std::memory_order_relaxed);
    mqtt.setServer(brokerDial.address, brokerDial.port);
    transport.beginService();
    brokerDial.handshakeSuccess = mqtt.connect(founderApp::deviceId(), brokerDial.user, brokerDial.password,
                                               (base + "/availability").c_str(), 1, true, "offline");
    transport.finishService();
    brokerDial.handshakeMs = uint32_t(millis()) - brokerDial.tcpFinishedAt;
    if (!brokerDial.handshakeSuccess && transport.fd() >= 0) transport.stop();
  }
  memset(brokerDial.password, 0, sizeof(brokerDial.password));
  brokerDial.freeStackBytes = uxTaskGetStackHighWaterMark(nullptr);
  brokerDial.phase.store(DialPhase::Complete, std::memory_order_release);
  vTaskDelete(nullptr);
}

static void trimDisabledBrokerBuffer() {
  if (!brokerDial.pending && !*config.host && mqtt.getBufferSize() != MQTT_MAX_PACKET_SIZE) {
    mqtt.setBufferSize(MQTT_MAX_PACKET_SIZE);
  }
}

static void discardBrokerSession() {
  brokerDial.usable = false;
  if (brokerDial.pending && brokerDial.phase.load(std::memory_order_acquire) == DialPhase::Complete) {
    brokerDial.pending = false;
    if (transport.fd() >= 0) transport.stop();
    trimDisabledBrokerBuffer();
  }
}

static bool prepareBrokerSession() {
  if (!brokerDial.pending) {
    IPAddress address;
    if (!resolveBrokerAddress(address)) return false;
    if (mqtt.getBufferSize() != FullPacketBufferBytes && !mqtt.setBufferSize(FullPacketBufferBytes)) {
      return false;
    }
    brokerDial.address = address;
    brokerDial.port = config.port;
    strcpy(brokerDial.user, config.user);
    strcpy(brokerDial.password, config.password);
    brokerDial.phase.store(DialPhase::Tcp, std::memory_order_relaxed);
    brokerDial.pending = brokerDial.usable = true;
    if (xTaskCreate(dialBroker, "mqtt-connect", 4096, nullptr, 1, nullptr) != pdPASS) {
      brokerDial.pending = brokerDial.usable = false;
      memset(brokerDial.password, 0, sizeof(brokerDial.password));
      countFailure(brokerDial.failures);
      return false;
    }
  }
  if (brokerDial.phase.load(std::memory_order_acquire) != DialPhase::Complete) return false;

  if (!brokerDial.usable) {
    discardBrokerSession();
    return false;
  }
  brokerDial.pending = false;
  lastAttempt = brokerDial.handshakeSuccess ? brokerDial.tcpFinishedAt : uint32_t(millis());
  brokerDial.measured = true;
  brokerDial.lastMs = brokerDial.tcpMs;
  if (brokerDial.lastMs > brokerDial.maxMs) brokerDial.maxMs = brokerDial.lastMs;
  if (brokerDial.freeStackBytes < brokerDial.minFreeStackBytes) {
    brokerDial.minFreeStackBytes = brokerDial.freeStackBytes;
  }
  if (!brokerDial.tcpSuccess) {
    countFailure(brokerDial.failures);
    return false;
  }
  connectAttempted = true;
  lastConnectMs = brokerDial.handshakeMs;
  if (lastConnectMs > maxConnectMs) maxConnectMs = lastConnectMs;
  return brokerDial.handshakeSuccess;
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
    countFailure(telemetryBuildFailures);
    return;
  }
  // PubSubClient reserves its maximum header plus two topic-length bytes.
  if (MQTT_MAX_HEADER_SIZE + 2 + topic.length() + payload.length() > mqtt.getBufferSize()) {
    countFailure(telemetryOversizeSkips);
    return;
  }
  const int64_t sendStart = esp_timer_get_time();
  const bool sent = mqtt.publish(topic.c_str(), payload.c_str(), false);
  timing.sendMeasured = true;
  timing.hasSendPeak = true;
  timing.lastSendUs = uint32_t(esp_timer_get_time() - sendStart);
  if (timing.lastSendUs > timing.maxSendUs) timing.maxSendUs = timing.lastSendUs;
  if (!sent) {
    countFailure(telemetryPublishFailures);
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
  mqtt.setSocketTimeout(SocketTimeoutSeconds);
  transport.setTimeout(SocketTimeoutSeconds);
  mqtt.setCallback([](char*, byte* bytes, unsigned length) {
    if (!transport.takeLivePublishHeader()) {
      countFailure(commandFrameDrops);
      return;
    }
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
    if (founderJson::readStrictObject(body, request) && request["cmd_id"].is<const char*>()) {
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
  const auto host = j["host"].as<JsonString>();
  const auto user = j["user"].as<JsonString>();
  const auto password = j["password"].as<JsonString>();
  const unsigned port = j["port"];
  Config next;
  const auto copyText = [](JsonString value, char* target, size_t capacity) {
    if (value.size() >= capacity || !text(value.c_str(), value.size()) ||
        strlen(value.c_str()) != value.size()) {
      return false;
    }
    memcpy(target, value.c_str(), value.size() + 1);
    return true;
  };
  if (port < 1 || port > 65535 ||
      !copyText(host, next.host, sizeof(next.host)) ||
      !copyText(user, next.user, sizeof(next.user)) ||
      !copyText(password, next.password, sizeof(next.password))) {
    return false;
  }
  next.port = port;
  if (prefs.putBytes("config", &next, sizeof(next)) != sizeof(next)) {
    return false;
  }
  if (!brokerDial.pending) {
    if (mqtt.connected()) {
      mqtt.publish((base + "/availability").c_str(), "offline", true);
    }
    mqtt.disconnect();
  }
  config = next;
  configurationOk = true;
  brokerLookup.usable = false;
  discardBrokerSession();
  trimDisabledBrokerBuffer();
  lastAttempt = millis() - RetryIntervalMs;
  return true;
}
void loop() {
  if (!wifiOTA_isConnected() || wifiOTA_requiresSetup() || wifiOTA_isTesting()) {
    brokerLookup.usable = false;
    discardBrokerSession();
    if (!brokerDial.pending && mqtt.connected()) {
      mqtt.disconnect();
    }
    return;
  }
  if (!connected()) {
    if (!prepareBrokerSession()) return;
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
  transport.beginService();
  mqtt.loop();
  if (transport.finishService()) countFailure(receiveBudgetDisconnects);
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
  return !brokerDial.pending && mqtt.connected();
}
void appendConfig(JsonObject j) {
  j["host"] = config.host;
  j["port"] = config.port;
  j["user"] = config.user;
  j["configured"] = *config.host != 0;
  j["settings_ok"] = configurationOk;
  j["connected"] = connected();
  j["command_ack_failures"] = commandAckFailures;
  j["command_frame_drops"] = commandFrameDrops;
  j["telemetry_build_failures"] = telemetryBuildFailures;
  j["telemetry_oversize_skips"] = telemetryOversizeSkips;
  j["telemetry_publish_failures"] = telemetryPublishFailures;
  if (connectAttempted) j["transport_write_failures"] = transport.failedWrites();
  if (*config.host || brokerLookup.failures || brokerLookup.measured) {
    j["broker_lookup_pending"] = brokerLookup.pending && brokerLookup.usable;
    j["broker_lookup_failures"] = brokerLookup.failures;
    if (brokerLookup.measured) {
      j["last_broker_lookup_ms"] = brokerLookup.lastMs;
      j["max_broker_lookup_ms"] = brokerLookup.maxMs;
    }
  }
  if (*config.host || brokerDial.failures || brokerDial.measured) {
    const auto phase = brokerDial.phase.load(std::memory_order_relaxed);
    const bool active = brokerDial.pending && brokerDial.usable;
    j["tcp_connect_pending"] = active && phase == DialPhase::Tcp;
    j["broker_handshake_pending"] = active && phase == DialPhase::Handshake;
    j["tcp_connect_failures"] = brokerDial.failures;
    if (brokerDial.measured) {
      j["last_tcp_connect_ms"] = brokerDial.lastMs;
      j["max_tcp_connect_ms"] = brokerDial.maxMs;
      j["minimum_free_mqtt_connect_stack"] = brokerDial.minFreeStackBytes;
    }
  }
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
    j["receive_budget_disconnects"] = receiveBudgetDisconnects;
  }
}
}  // namespace founderNetwork
