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
#include <memory>
#include <new>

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
static constexpr unsigned MaxCommandPayloadBytes = 4096;

static void incrementCounter(uint32_t& count) {
  if (count != UINT32_MAX) ++count;
}

class BrokerTransport : public WiFiClient {
 public:
  enum class ReceiveResult { Ok, Deadline, InvalidFrame };

  // PubSubClient uses the prepared socket. If it closed before the
  // handshake, the library must not initiate a synchronous connection.
  int connect(IPAddress, uint16_t) override { return 0; }
  int connect(const char*, uint16_t) override { return 0; }

  bool allocateReceiveBuffer() {
    if (!packet) packet.reset(new (std::nothrow) uint8_t[MaxPacketBytes]);
    return bool(packet);
  }

  void releaseReceiveBuffer() {
    resetFrame();
    packet.reset();
  }

  void stop() override {
    resetFrame();
    WiFiClient::stop();
  }

  void beginHandshake() {
    resetFrame();
    handshakeStarted = millis();
    handshaking = true;
  }

  void finishHandshake() {
    handshaking = false;
    resetFrame();
  }

  void beginService() {
    receiveResult = ReceiveResult::Ok;
    headerTaken = false;
    fillFrame();
    servicing = true;
  }

  ReceiveResult finishService() {
    servicing = false;
    if (frameSize && packetSize == frameSize) resetFrame();
    return receiveResult;
  }

  int available() override {
    if (handshaking && fd() >= 0) {
      if (uint32_t(millis()) - handshakeStarted >= ReceiveBudgetMs) stop();
      else if (!frameSize || packetSize < frameSize) fillFrame();
    }
    if (!servicing && !handshaking) return WiFiClient::available();
    return frameSize == packetSize ? int(frameSize - readOffset) : 0;
  }

  int read() override {
    if (!servicing && !handshaking) return WiFiClient::read();
    return available() ? packet[readOffset++] : -1;
  }

  bool takeLivePublishHeader() {
    constexpr int PacketTypeMask = 0xf0, PublishType = 0x30, RetainFlag = 0x01;
    if (!servicing || headerTaken || !frameSize || readOffset != frameSize) return false;
    headerTaken = true;
    return (packet[0] & (PacketTypeMask | RetainFlag)) == PublishType;
  }

  // PubSubClient 2.8 serializes a QoS 0 publish into its owned packet buffer.
  // While this frame is pending the main loop defers all other MQTT operations.
  bool captureSnapshot = false;
  const uint8_t* snapshotBytes = nullptr;
  size_t snapshotRemaining = 0;

  void countShortWrite() {
    if (shortWrites.load(std::memory_order_relaxed) != UINT32_MAX)
      shortWrites.fetch_add(1, std::memory_order_relaxed);
  }

  size_t write(uint8_t byte) override {
    return write(&byte, 1);
  }

  size_t write(const uint8_t* bytes, size_t length) override {
    if (captureSnapshot) {
      snapshotBytes = bytes;
      snapshotRemaining = length;
      return length;
    }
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
      countShortWrite();
      stop();
    }
    return written;
  }

  uint32_t failedWrites() const { return shortWrites.load(std::memory_order_relaxed); }

 private:
  static constexpr size_t MaxTopicBytes = 128;
  static constexpr size_t MaxPacketBytes = MaxCommandPayloadBytes + MaxTopicBytes + MQTT_MAX_HEADER_SIZE + 4;
  static constexpr size_t ReadBytesPerPass = 512;
  static constexpr uint32_t ReceiveBudgetMs = 1000;
  static constexpr uint32_t WriteBudgetMs = 100;

  void resetFrame() {
    packetSize = frameSize = headerSize = readOffset = remainingBytes = 0;
  }

  void failReceive(ReceiveResult reason) {
    receiveResult = reason;
    stop();
  }

  void fillFrame() {
    if (packetSize && uint32_t(millis()) - packetStarted >= ReceiveBudgetMs) {
      failReceive(ReceiveResult::Deadline);
      return;
    }
    if (!packet) return;

    size_t budget = ReadBytesPerPass;
    // Assemble the MQTT header first so the bulk read stops at this frame.
    while (!frameSize && WiFiClient::available() > 0) {
      const int next = WiFiClient::read();
      if (next < 0) return;
      if (!packetSize) packetStarted = millis();
      packet[packetSize++] = uint8_t(next);
      --budget;
      if (packetSize == 1) continue;
      remainingBytes |= size_t(next & 0x7f) << (7 * (packetSize - 2));
      if (remainingBytes + packetSize > MaxPacketBytes ||
          (packetSize == MQTT_MAX_HEADER_SIZE && (next & 0x80))) {
        failReceive(ReceiveResult::InvalidFrame);
        return;
      }
      if (!(next & 0x80)) {
        headerSize = packetSize;
        frameSize = headerSize + remainingBytes;
      }
    }

    if (!frameSize) return;
    if (packetSize < frameSize) {
      const int available = WiFiClient::available();
      if (available <= 0) return;
      size_t count = frameSize - packetSize;
      if (count > size_t(available)) count = size_t(available);
      if (count > budget) count = budget;
      const int received = WiFiClient::read(packet.get() + packetSize, count);
      if (received > 0) packetSize += size_t(received);
    }
    if (frameSize && packetSize == frameSize && !supportedFrame()) {
      failReceive(ReceiveResult::InvalidFrame);
    }
  }

  bool supportedFrame() const {
    constexpr uint8_t PacketTypeMask = 0xf0, PublishType = 0x30;
    if (handshaking) return packet[0] == 0x20 && remainingBytes == 2;
    if ((packet[0] & PacketTypeMask) != PublishType) return true;
    const unsigned qos = (packet[0] >> 1) & 3;
    if (qos > 1 || remainingBytes < 2) return false;
    const auto* topic = packet.get() + headerSize;
    const size_t topicLength = (size_t(topic[0]) << 8) | topic[1];
    const size_t prefix = 2 + topicLength + (qos ? 2 : 0);
    return topicLength > 0 && topicLength <= MaxTopicBytes && prefix <= remainingBytes &&
           !memchr(topic + 2, 0, topicLength);
  }

  std::unique_ptr<uint8_t[]> packet;
  size_t packetSize = 0, frameSize = 0, headerSize = 0, readOffset = 0, remainingBytes = 0;
  uint32_t packetStarted = 0, handshakeStarted = 0;
  std::atomic<uint32_t> shortWrites{0};
  bool servicing = false, handshaking = false, headerTaken = false;
  ReceiveResult receiveResult = ReceiveResult::Ok;
};
static BrokerTransport transport;
static PubSubClient mqtt(transport);
static constexpr uint16_t FullPacketBufferBytes = 32768;
static constexpr unsigned MaxCommandAckBytes = 2048;
static constexpr uint32_t RetryIntervalMs = 30000;
static constexpr uint32_t TelemetryIntervalMs = 10000;
static constexpr uint16_t SocketTimeoutSeconds = 1;
static String base;
static constexpr char TopicPrefix[] = "grova/v1/cubes/";
static char commandTopic[64];
static uint32_t lastAttempt = 0, lastTelemetry = 0;
static bool virtualTelemetryPending = false;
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
static uint32_t sessionCount = 0;
static uint32_t commandAckFailures = 0;
static uint32_t commandFrameDrops = 0;
static bool serviced = false;
static uint32_t lastServiceUs = 0, maxServiceUs = 0;
static uint32_t receiveBudgetDisconnects = 0;
static uint32_t receiveFrameDisconnects = 0;
struct SnapshotMetrics {
  bool measured = false, sendMeasured = false, hasSendPeak = false;
  uint32_t lastBuildUs = 0, maxBuildUs = 0;
  uint32_t lastSendUs = 0, maxSendUs = 0;
  uint32_t lastBytes = 0, maxBytes = 0;
  uint32_t buildFailures = 0, oversizeSkips = 0, publishFailures = 0, publishedCount = 0;

  void appendTiming(JsonObject timing) const {
    timing["last_build_us"] = lastBuildUs;
    timing["max_build_us"] = maxBuildUs;
    timing["last_bytes"] = lastBytes;
    timing["max_bytes"] = maxBytes;
    if (sendMeasured) timing["last_send_us"] = lastSendUs;
    if (hasSendPeak) timing["max_send_us"] = maxSendUs;
  }
};
static SnapshotMetrics statusTelemetry, virtualTelemetry;
static uint32_t compactStatusPublishes = 0;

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
      incrementCounter(brokerLookup.failures);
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
    incrementCounter(brokerLookup.failures);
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
    transport.beginHandshake();
    brokerDial.handshakeSuccess = mqtt.connect(founderApp::deviceId(), brokerDial.user, brokerDial.password,
                                               (base + "/availability").c_str(), 1, true, "offline");
    transport.finishHandshake();
    brokerDial.handshakeMs = uint32_t(millis()) - brokerDial.tcpFinishedAt;
    if (!brokerDial.handshakeSuccess && transport.fd() >= 0) transport.stop();
  }
  memset(brokerDial.password, 0, sizeof(brokerDial.password));
  brokerDial.freeStackBytes = uxTaskGetStackHighWaterMark(nullptr);
  brokerDial.phase.store(DialPhase::Complete, std::memory_order_release);
  vTaskDelete(nullptr);
}

static void trimDisabledBrokerBuffer() {
  if (!brokerDial.pending && !*config.host) {
    transport.releaseReceiveBuffer();
    if (mqtt.getBufferSize() != MQTT_MAX_PACKET_SIZE) mqtt.setBufferSize(MQTT_MAX_PACKET_SIZE);
  }
}

static void discardBrokerSession() {
  virtualTelemetryPending = false;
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
    if (!transport.allocateReceiveBuffer()) {
      mqtt.setBufferSize(MQTT_MAX_PACKET_SIZE);
      lastAttempt = millis();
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
      incrementCounter(brokerDial.failures);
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
    incrementCounter(brokerDial.failures);
    return false;
  }
  connectAttempted = true;
  lastConnectMs = brokerDial.handshakeMs;
  if (lastConnectMs > maxConnectMs) maxConnectMs = lastConnectMs;
  return brokerDial.handshakeSuccess;
}

static SnapshotMetrics* sending = nullptr;
static bool sendingCompact = false;
static int64_t sendStartUs = 0;

static void finishSnapshot(bool sent) {
  auto& timing = *sending;
  timing.sendMeasured = timing.hasSendPeak = true;
  timing.lastSendUs = uint32_t(esp_timer_get_time() - sendStartUs);
  if (timing.lastSendUs > timing.maxSendUs) timing.maxSendUs = timing.lastSendUs;
  if (sent) {
    incrementCounter(timing.publishedCount);
    if (sendingCompact) incrementCounter(compactStatusPublishes);
  } else {
    incrementCounter(timing.publishFailures);
    if (transport.snapshotRemaining || sending == &statusTelemetry) transport.stop();
  }
  sending = nullptr;
  transport.snapshotBytes = nullptr;
  transport.snapshotRemaining = 0;
}

static void advanceSnapshot() {
  // One nonblocking socket call per loop, with an overall one-second deadline.
  if (transport.fd() >= 0 && esp_timer_get_time() - sendStartUs < 1000000) {
    const int sent = lwip_send(transport.fd(), transport.snapshotBytes,
                               transport.snapshotRemaining, MSG_DONTWAIT);
    if (sent > 0) {
      transport.snapshotBytes += sent;
      transport.snapshotRemaining -= size_t(sent);
      if (!transport.snapshotRemaining) finishSnapshot(true);
      return;
    }
    if (sent < 0 && (errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR)) return;
  }
  transport.countShortWrite();
  finishSnapshot(false);
}

static void publishSnapshot(bool virtualSignals) {
  const int64_t buildStart = esp_timer_get_time();
  String topic = base;
  const bool topicBuilt = topic.length() == base.length() &&
                          topic.concat(virtualSignals ? "/virtual-signals" : "/telemetry");
  // PubSubClient reserves its maximum header plus two topic-length bytes.
  const size_t overhead = MQTT_MAX_HEADER_SIZE + 2 + topic.length();
  const size_t capacity = mqtt.getBufferSize();
  founderApp::StatusBudget budget{capacity > overhead ? capacity - overhead : 0};
  String payload;
  bool payloadBuilt = false;
  if (topicBuilt) {
    if (virtualSignals) {
      payloadBuilt = founderVirtualSensors::telemetry(payload);
    } else {
      payload = founderApp::status(founderApp::StatusView::Mqtt, &budget);
      payloadBuilt = payload.length() > 0;
    }
  }
  auto& timing = virtualSignals ? virtualTelemetry : statusTelemetry;
  timing.measured = true;
  timing.sendMeasured = false;
  timing.lastBuildUs = uint32_t(esp_timer_get_time() - buildStart);
  timing.lastBytes = payload.length();
  if (timing.lastBuildUs > timing.maxBuildUs) timing.maxBuildUs = timing.lastBuildUs;
  if (timing.lastBytes > timing.maxBytes) timing.maxBytes = timing.lastBytes;
  if (!payloadBuilt || !payload.length()) {
    incrementCounter(timing.buildFailures);
    return;
  }
  if (overhead + payload.length() > capacity) {
    incrementCounter(timing.oversizeSkips);
    return;
  }
  sending = &timing;
  sendingCompact = budget.compact;
  sendStartUs = esp_timer_get_time();
  transport.captureSnapshot = true;
  const bool queued = mqtt.publish(topic.c_str(), payload.c_str(), false);
  transport.captureSnapshot = false;
  if (queued && transport.snapshotRemaining) advanceSnapshot();
  else finishSnapshot(queued);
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
  base = TopicPrefix;
  base += founderApp::deviceId();
  const int topicSize = snprintf(commandTopic, sizeof(commandTopic), "%s%s/command",
                                 TopicPrefix, founderApp::deviceId());
  if (topicSize <= 0 || size_t(topicSize) >= sizeof(commandTopic)) commandTopic[0] = 0;
  mqtt.setSocketTimeout(SocketTimeoutSeconds);
  transport.setTimeout(SocketTimeoutSeconds);
  mqtt.setCallback([](char* receivedTopic, byte* bytes, unsigned length) {
    if (!transport.takeLivePublishHeader() || !receivedTopic || !*commandTopic ||
        strcmp(receivedTopic, commandTopic)) {
      incrementCounter(commandFrameDrops);
      return;
    }
    if (length > MaxCommandPayloadBytes || (length && memchr(bytes, 0, length))) return;
    String body;
    if (length && !body.concat(reinterpret_cast<const char*>(bytes), length)) return;
    String response;
    founderApp::CommandReceipt receipt;
    const bool accepted = founderApp::command(body, response, true, &receipt);
    JsonDocument detail;
    const bool hasDetail = !deserializeJson(detail, response);
    JsonDocument answer;
    answer["ok"] = accepted;
    if (hasDetail && detail["message"].is<const char*>()) {
      answer["message"] = detail["message"].as<JsonString>();
    } else {
      answer["message"] = accepted ? "Command accepted" : "Command rejected";
    }
    if (hasDetail && detail["error"].is<const char*>()) {
      answer["error"] = detail["error"].as<JsonString>();
    } else if (!accepted) {
      answer["error"] = "COMMAND_REJECTED";
    }
    if (receipt.hasId) {
      answer["cmd_id"] = JsonString(receipt.id, true);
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
  if (sending) finishSnapshot(false);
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
    if (sending) finishSnapshot(false);
    brokerLookup.usable = false;
    discardBrokerSession();
    if (!brokerDial.pending && mqtt.connected()) {
      mqtt.disconnect();
    }
    return;
  }
  if (sending) {
    advanceSnapshot();
    return;
  }
  if (!connected()) {
    virtualTelemetryPending = false;
    if (!prepareBrokerSession()) return;
    if (!*commandTopic || !mqtt.subscribe(commandTopic, 0) ||
        !mqtt.publish((base + "/availability").c_str(), "online", true)) {
      incrementCounter(sessionSetupFailures);
      transport.stop();  // Leave the broker's offline Will armed.
      return;
    }
    incrementCounter(sessionCount);
    lastTelemetry = millis() - TelemetryIntervalMs;
  }
  if (!mqtt.connected()) return;
  const int64_t serviceStarted = esp_timer_get_time();
  transport.beginService();
  mqtt.loop();
  const auto receive = transport.finishService();
  if (receive == BrokerTransport::ReceiveResult::Deadline) incrementCounter(receiveBudgetDisconnects);
  if (receive == BrokerTransport::ReceiveResult::InvalidFrame) incrementCounter(receiveFrameDisconnects);
  serviced = true;
  lastServiceUs = uint32_t(esp_timer_get_time() - serviceStarted);
  if (lastServiceUs > maxServiceUs) maxServiceUs = lastServiceUs;
  if (!mqtt.connected()) {
    virtualTelemetryPending = false;
    return;
  }
  const uint32_t now = millis();
  if (virtualTelemetryPending) {
    virtualTelemetryPending = false;
    publishSnapshot(true);
  } else if (now - lastTelemetry >= TelemetryIntervalMs) {
    lastTelemetry = now;
    publishSnapshot(false);
    virtualTelemetryPending = mqtt.connected();
  }
}
bool connected() {
  return !brokerDial.pending && mqtt.connected();
}
void appendStatus(JsonObject j, bool includeBrokerDetails) {
  if (includeBrokerDetails) {
    j["host"] = config.host;
    j["port"] = config.port;
    j["user"] = config.user;
  }
  j["configured"] = *config.host != 0;
  j["settings_ok"] = configurationOk;
  j["connected"] = connected();
  j["session_count"] = sessionCount;
  j["command_ack_failures"] = commandAckFailures;
  j["command_frame_drops"] = commandFrameDrops;
  j["telemetry_build_failures"] = statusTelemetry.buildFailures;
  j["telemetry_oversize_skips"] = statusTelemetry.oversizeSkips;
  j["telemetry_publish_failures"] = statusTelemetry.publishFailures;
  j["telemetry_published_count"] = statusTelemetry.publishedCount;
  j["telemetry_compact_published_count"] = compactStatusPublishes;
  j["virtual_telemetry_published_count"] = virtualTelemetry.publishedCount;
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
  if (statusTelemetry.measured) statusTelemetry.appendTiming(j["telemetry_timing"].to<JsonObject>());
  if (virtualTelemetry.measured) {
    auto timing = j["virtual_telemetry_timing"].to<JsonObject>();
    virtualTelemetry.appendTiming(timing);
    timing["build_failures"] = virtualTelemetry.buildFailures;
    timing["oversize_skips"] = virtualTelemetry.oversizeSkips;
    timing["publish_failures"] = virtualTelemetry.publishFailures;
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
    j["receive_frame_disconnects"] = receiveFrameDisconnects;
  }
}
}  // namespace founderNetwork
