#include "controller/network.h"
#include "controller/mqtt_tls.h"
#include "controller/mqtt_inputs.h"
#include "modules/time_sync.h"

#include <Preferences.h>
#include <PubSubClient.h>
#include <WiFi.h>
#include <esp_timer.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <lwip/dns.h>
#include <lwip/sockets.h>
#include <lwip/tcpip.h>

#include <algorithm>
#include <atomic>
#include <cerrno>
#include <cstring>
#include <memory>
#include <new>

#include "controller/app.h"
#include "controller/access.h"
#include "controller/output_test.h"
#include "controller/json_response.h"
#include "controller/storage_checksum.h"
#include "controller/storage_readback.h"
#include "controller/virtual_sensors.h"
#include "modules/wifi_ota.h"
namespace founderNetwork {
struct Config {
  uint32_t version = 1;
  uint16_t port = 1883;
  char host[129] = {}, user[65] = {}, password[129] = {};
  uint8_t reserved[3] = {};
};
static_assert(sizeof(Config) == 332, "Preserve the legacy MQTT record layout");
struct CheckedConfig {
  Config value;
  uint32_t checksum;
};
static Config config;
static constexpr size_t MaxCaBytes = 3072;
// TLS records retain the NUL-terminated authority directly after the fixed fields.
static std::unique_ptr<char[]> tlsRecord;
static const char* savedAuthority() { return tlsRecord.get() + sizeof(Config); }
static Preferences prefs;
static bool ready = false;
static bool configurationOk = false;
static bool inputsOk = true;
static uint32_t inputDrops = 0;
static char inputPrefix[72] = {};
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
    tls.reset();
    WiFiClient::stop();
  }

  TlsResult startTls(const char* hostname, const char* ca, uint32_t epoch) {
    tls.reset(new (std::nothrow) BrokerTls);
    return tls ? tls->connect(fd(), hostname, ca, epoch) : TlsResult::Setup;
  }

  int dial(IPAddress address, uint16_t port, int timeoutMs) {
    tls.reset();
    return WiFiClient::connect(address, port, timeoutMs);
  }

  int sendSome(const uint8_t* bytes, size_t length) {
    return tls ? tls->write(bytes, length) : lwip_send(fd(), bytes, length, MSG_DONTWAIT);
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

  // Share one retry allowance across subscriptions, availability and command replies
  // in this loop pass. The connection worker owns its separate handshake budget.
  struct WritePass {
    explicit WritePass(BrokerTransport& transport) : owner(transport) {
      owner.inWritePass = true;
      owner.serviceWriteBudgetMs = WriteBudgetMs;
    }
    ~WritePass() { owner.inWritePass = false; }
    BrokerTransport& owner;
  };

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
    if (!servicing && !handshaking) return tls ? 0 : WiFiClient::available();
    return frameSize == packetSize ? int(frameSize - readOffset) : 0;
  }

  int read() override {
    if (!servicing && !handshaking) return tls ? -1 : WiFiClient::read();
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
    const uint32_t budget = inWritePass ? serviceWriteBudgetMs : WriteBudgetMs;
    size_t written = 0;
    while (written < length && uint32_t(millis()) - started < budget) {
      // Only the main loop owns supervised output tests. The handshake
      // worker writes outside WritePass and must never touch the drivers.
      if (inWritePass) founderOutputTest::loop();
      const auto sent = sendSome(bytes + written, length - written);
      if (sent > 0) {
        written += size_t(sent);
      } else if (sent < 0 && (errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR)) {
        delay(1);
      } else {
        break;
      }
    }
    if (inWritePass) {
      founderOutputTest::loop();
      serviceWriteBudgetMs -= std::min(budget, uint32_t(millis()) - started);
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

  int readSome(uint8_t* destination, size_t limit) {
    if (tls) {
      const int n = tls->read(destination, limit);
      if (n < 0 && errno != EAGAIN) stop();
      return n;
    }
    int readyBytes = WiFiClient::available();
    if (readyBytes <= 0) return 0;
    return WiFiClient::read(destination, std::min(limit, size_t(readyBytes)));
  }

  void fillFrame() {
    if (packetSize && uint32_t(millis()) - packetStarted >= ReceiveBudgetMs) {
      failReceive(ReceiveResult::Deadline);
      return;
    }
    if (!packet) return;

    size_t budget = ReadBytesPerPass;
    // Assemble the MQTT header first so the bulk read stops at this frame.
    while (!frameSize) {
      uint8_t next;
      if (readSome(&next, 1) != 1) return;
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
      const int received = readSome(packet.get() + packetSize, std::min(frameSize - packetSize, budget));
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
  std::unique_ptr<BrokerTls> tls;
  size_t packetSize = 0, frameSize = 0, headerSize = 0, readOffset = 0, remainingBytes = 0;
  uint32_t packetStarted = 0, handshakeStarted = 0, serviceWriteBudgetMs = 0;
  std::atomic<uint32_t> shortWrites{0};
  bool inWritePass = false, servicing = false, handshaking = false, headerTaken = false;
  ReceiveResult receiveResult = ReceiveResult::Ok;
};
static BrokerTransport transport;
static PubSubClient mqtt(transport);
static constexpr uint16_t FullPacketBufferBytes = 32768;
static constexpr unsigned MaxCommandAckBytes = 2048;
static constexpr uint32_t RetryIntervalMs = 30000;
static constexpr uint32_t MaxRetryIntervalMs = 300000;
static constexpr uint32_t TelemetryIntervalMs = 10000;
static constexpr uint16_t SocketTimeoutSeconds = 1;
static String base;
static constexpr char TopicPrefix[] = "grova/v1/cubes/";
static char commandTopic[64];
static uint32_t lastAttempt = 0, lastTelemetry = 0;
static uint32_t failureCooldownMs = 0;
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
enum class DialPhase : uint8_t { Tcp, Tls, Handshake, Complete };
static struct {
  // The worker owns both transport and PubSubClient until completion.
  IPAddress address;
  uint16_t port = 0;
  char user[sizeof(Config::user)] = {}, password[sizeof(Config::password)] = {};
  std::unique_ptr<char[]> authority;
  uint32_t epoch = 0;
  uint32_t tlsMs = 0;
  TlsResult tlsResult = TlsResult::Ok;
  std::atomic<DialPhase> phase{DialPhase::Complete};
  bool pending = false, usable = false, tcpSuccess = false, handshakeSuccess = false, measured = false;
  uint32_t tcpFinishedAt = 0, tcpMs = 0, handshakeMs = 0, lastMs = 0, maxMs = 0, failures = 0;
  uint32_t freeStackBytes = 0, minFreeStackBytes = UINT32_MAX;
} brokerDial;
static bool connectAttempted = false;
static uint32_t lastConnectMs = 0, maxConnectMs = 0;
static uint32_t sessionSetupFailures = 0;
static uint32_t tlsFailures = 0;
static TlsResult lastTlsResult = TlsResult::Ok;
static bool tlsMeasured = false;
static uint32_t lastTlsMs = 0, maxTlsMs = 0;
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

static bool retryAfterFailure() {
  lastAttempt = millis();
  failureCooldownMs = failureCooldownMs ? std::min(MaxRetryIntervalMs, failureCooldownMs * 2) : RetryIntervalMs;
  return false;
}

static bool resolveBrokerAddress(IPAddress& address) {
  const uint32_t now = millis();
  if (!brokerLookup.pending) {
    if (!*config.host || now - lastAttempt < std::max(RetryIntervalMs, failureCooldownMs)) return false;
    if (tlsRecord && !getEpochSeconds()) return false;
    lastAttempt = brokerLookup.started = now;
    strcpy(brokerLookup.host, config.host);
    brokerLookup.complete.store(false, std::memory_order_relaxed);
    if (tcpip_try_callback(startBrokerLookup, nullptr) != ERR_OK) {
      incrementCounter(brokerLookup.failures);
      return retryAfterFailure();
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
    return retryAfterFailure();
  }
  address = IPAddress{brokerLookup.address};
  return true;
}

static void dialBroker(void*) {
  const uint32_t started = millis();
  brokerDial.tcpSuccess = transport.dial(brokerDial.address, brokerDial.port, SocketTimeoutSeconds * 1000) == 1;
  brokerDial.tcpFinishedAt = millis();
  brokerDial.tcpMs = brokerDial.tcpFinishedAt - started;
  brokerDial.handshakeSuccess = false;
  brokerDial.tlsResult = TlsResult::Ok;
  if (brokerDial.tcpSuccess && brokerDial.authority) {
    brokerDial.phase.store(DialPhase::Tls, std::memory_order_relaxed);
    brokerDial.tlsResult = transport.startTls(brokerLookup.host, brokerDial.authority.get(), brokerDial.epoch);
    brokerDial.tlsMs = uint32_t(millis()) - brokerDial.tcpFinishedAt;
  }
  if (brokerDial.tcpSuccess && brokerDial.tlsResult == TlsResult::Ok) {
    const uint32_t mqttStarted = millis();
    brokerDial.phase.store(DialPhase::Handshake, std::memory_order_relaxed);
    mqtt.setServer(brokerDial.address, brokerDial.port);
    transport.beginHandshake();
    brokerDial.handshakeSuccess = mqtt.connect(founderApp::deviceId(), brokerDial.user, brokerDial.password,
                                               (base + "/availability").c_str(), 1, true, "offline");
    transport.finishHandshake();
    brokerDial.handshakeMs = uint32_t(millis()) - mqttStarted;
  }
  if (!brokerDial.handshakeSuccess && transport.fd() >= 0) transport.stop();
  brokerDial.authority.reset();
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
    if (tlsRecord) {
      brokerDial.epoch = getEpochSeconds();
      if (!brokerDial.epoch) return false;
      const size_t size = strlen(savedAuthority()) + 1;
      brokerDial.authority.reset(new (std::nothrow) char[size]);
      if (!brokerDial.authority) return retryAfterFailure();
      memcpy(brokerDial.authority.get(), savedAuthority(), size);
    } else {
      brokerDial.authority.reset();
    }
    if (mqtt.getBufferSize() != FullPacketBufferBytes && !mqtt.setBufferSize(FullPacketBufferBytes)) {
      return retryAfterFailure();
    }
    if (!transport.allocateReceiveBuffer()) {
      mqtt.setBufferSize(MQTT_MAX_PACKET_SIZE);
      return retryAfterFailure();
    }
    brokerDial.address = address;
    brokerDial.port = config.port;
    strcpy(brokerDial.user, config.user);
    strcpy(brokerDial.password, config.password);
    brokerDial.phase.store(DialPhase::Tcp, std::memory_order_relaxed);
    brokerDial.pending = brokerDial.usable = true;
    if (xTaskCreate(dialBroker, "mqtt-connect", tlsRecord ? 12288 : 4096, nullptr, 1, nullptr) != pdPASS) {
      brokerDial.pending = brokerDial.usable = false;
      brokerDial.authority.reset();
      memset(brokerDial.password, 0, sizeof(brokerDial.password));
      incrementCounter(brokerDial.failures);
      return retryAfterFailure();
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
    return retryAfterFailure();
  }
  lastTlsResult = brokerDial.tlsResult;
  if (tlsRecord) {
    tlsMeasured = true;
    lastTlsMs = brokerDial.tlsMs;
    maxTlsMs = std::max(maxTlsMs, lastTlsMs);
  }
  if (lastTlsResult != TlsResult::Ok) {
    incrementCounter(tlsFailures);
    return retryAfterFailure();
  }
  connectAttempted = true;
  lastConnectMs = brokerDial.handshakeMs;
  if (lastConnectMs > maxConnectMs) maxConnectMs = lastConnectMs;
  if (!brokerDial.handshakeSuccess) return retryAfterFailure();
  return true;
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
    const int sent = transport.sendSome(transport.snapshotBytes, transport.snapshotRemaining);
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
static bool tlsHostname(const char* host) {
  size_t label = 0;
  bool allNumeric = true;
  for (const char* c = host; *c; ++c) {
    if (*c == '.') {
      if (!label || c[-1] == '-') return false;
      label = 0;
      continue;
    }
    const bool digit = *c >= '0' && *c <= '9';
    const bool letter = (*c >= 'a' && *c <= 'z') || (*c >= 'A' && *c <= 'Z');
    if ((!digit && !letter && *c != '-') || (!label && *c == '-') || ++label > 63) return false;
    allNumeric &= digit;
  }
  return label && !allNumeric && host[strlen(host)-1] != '-';
}

static uint32_t inputsChecksum(JsonVariantConst inputs) {
  founderStorage::ChecksumWriter writer;
  serializeJson(inputs, writer);
  return writer.value;
}

static bool restoreInputs(JsonObjectConst document, founderMqttInputs::Bank& inputs) {
  if (!document["v"].is<unsigned>()) return false;
  const unsigned version = document["v"];
  if (version == 1) {
    if (document.size() != 2) return false;
  } else if (version == 2) {
    if (document.size() != 3 || !document["checksum"].is<uint32_t>() ||
        document["checksum"].as<uint32_t>() != inputsChecksum(document["inputs"])) return false;
  } else return false;
  return inputs.parse(document["inputs"]);
}

static bool loadBrokerConfig() {
  const size_t length = prefs.getBytesLength("config");
  if (length < sizeof(Config) || length > sizeof(CheckedConfig) + MaxCaBytes + 1) return false;
  CheckedConfig local{};
  std::unique_ptr<char[]> extended;
  char* bytes = reinterpret_cast<char*>(&local);
  if (length > sizeof(local)) {
    extended.reset(new (std::nothrow) char[length]);
    if (!extended) return false;
    bytes = extended.get();
  }
  if (prefs.getBytes("config", bytes, length) != length) return false;
  if (extended) memcpy(&local.value, bytes, sizeof(Config));
  const auto& saved = local.value;
  const bool checked = saved.version == 3 || saved.version == 4;
  const bool secure = saved.version == 2 || saved.version == 4;
  if (!checked && !secure && saved.version != 1) return false;
  size_t payload = length;
  if (checked) {
    if (length < sizeof(CheckedConfig)) return false;
    payload -= sizeof(uint32_t);
    uint32_t checksum;
    memcpy(&checksum, bytes + payload, sizeof(checksum));
    if (checksum != founderStorage::bytesChecksum(bytes, payload)) return false;
  }
  if (!saved.port || saved.host[128] || saved.user[64] || saved.password[128] ||
      !text(saved.host, 128) || !text(saved.user, 64) || !text(saved.password, 128)) return false;
  if (secure) {
    if (!extended || payload <= sizeof(Config) || payload > sizeof(Config) + MaxCaBytes + 1) return false;
    const char* ca = bytes + sizeof(Config);
    if (bytes[payload-1] || strlen(ca) + 1 != payload - sizeof(Config) ||
        (*saved.host && !tlsHostname(saved.host)) || !BrokerTls::validAuthority(ca)) return false;
    tlsRecord = std::move(extended);
  } else if (payload != sizeof(Config)) return false;
  config = saved;
  return true;
}

void begin() {
  ready = prefs.begin("founder-mqtt", false);
  founderMqttInputs::Bank inputs;
  using founderStorage::KeyState;
  const auto bindings = ready ? founderStorage::probeKey(prefs, "inputs") : KeyState::Inconsistent;
  inputsOk = bindings != KeyState::Inconsistent;
  if (bindings == KeyState::Present) {
    char stored[512];
    size_t size = prefs.getBytesLength("inputs");
    JsonDocument document;
    inputsOk = size && size <= sizeof(stored) && prefs.getBytes("inputs", stored, size) == size &&
               founderJson::readStrictObject(stored, size, document, 3) &&
               restoreInputs(document.as<JsonObjectConst>(), inputs);
  }
  founderMqttInputs::bank() = inputsOk ? inputs : founderMqttInputs::Bank{};
  config = Config{};
  tlsRecord.reset();
  const auto broker = ready ? founderStorage::probeKey(prefs, "config") : KeyState::Inconsistent;
  configurationOk = broker == KeyState::Missing || (broker == KeyState::Present && loadBrokerConfig());
  base = TopicPrefix;
  base += founderApp::deviceId();
  snprintf(inputPrefix, sizeof(inputPrefix), "%s%s/input/", TopicPrefix, founderApp::deviceId());
  const int topicSize = snprintf(commandTopic, sizeof(commandTopic), "%s%s/command",
                                 TopicPrefix, founderApp::deviceId());
  if (topicSize <= 0 || size_t(topicSize) >= sizeof(commandTopic)) commandTopic[0] = 0;
  mqtt.setSocketTimeout(SocketTimeoutSeconds);
  transport.setTimeout(SocketTimeoutSeconds);
  mqtt.setCallback([](char* receivedTopic, byte* bytes, unsigned length) {
    const bool live = transport.takeLivePublishHeader();
#ifdef GROVA_PAIRED_ACCESS
    // The existing external sensor protocol has no publisher signature.
    if (!tlsRecord || (receivedTopic && !strncmp(receivedTopic, inputPrefix, strlen(inputPrefix)))) {
      incrementCounter(inputDrops);
      return;
    }
#endif
    if (receivedTopic && !strncmp(receivedTopic, inputPrefix, strlen(inputPrefix))) {
      const auto* id = receivedTopic + strlen(inputPrefix);
      auto& inputs = founderMqttInputs::bank();
      for (unsigned i = 0; live && i < inputs.count; ++i) {
        if (!strcmp(id, inputs.entries[i].source + sizeof(founderMqttInputs::Prefix) - 1) &&
            inputs.accept(i, reinterpret_cast<const char*>(bytes), length, getEpochSeconds(), millis())) return;
      }
      incrementCounter(inputDrops);
      return;
    }
    if (!live || !receivedTopic || !*commandTopic ||
        strcmp(receivedTopic, commandTopic)) {
      incrementCounter(commandFrameDrops);
      return;
    }
    if (length > MaxCommandPayloadBytes || (length && memchr(bytes, 0, length))) return;
    const uint8_t* commandBytes = bytes;
#ifdef GROVA_PAIRED_ACCESS
    const auto role = founderAccess::mqttRole(founderApp::bootSession(), commandBytes, length);
    if (role == founderAccess::Role::None) {
      incrementCounter(commandFrameDrops);
      return;
    }
#endif
    String body;
    if (length && !body.concat(reinterpret_cast<const char*>(commandBytes), length)) return;
    String response;
    founderApp::CommandReceipt receipt;
#ifdef GROVA_PAIRED_ACCESS
    bool forbidden = false;
    const bool accepted = founderApp::authorizedCommand(body, response, true, &receipt, 0, role, forbidden);
#else
    const bool accepted = founderApp::command(body, response, true, &receipt);
#endif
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
bool configureInputs(JsonVariantConst list, JsonVariantConst expected) {
  founderMqttInputs::Bank next;
  if (!ready || !next.parse(list)) return false;
#ifdef GROVA_PAIRED_ACCESS
  if (next.count) return false;  // Allow clearing inherited unsigned inputs only.
#endif
  auto& current = founderMqttInputs::bank();
  if (!expected.isUnbound()) {
    founderMqttInputs::Bank prior;
    if (!prior.parse(expected) || !current.sameBindings(prior)) return false;
  }
  if (inputsOk && current.sameBindings(next)) return true;
  for (unsigned i = 0; i < next.count; ++i) {
    auto& input = next.entries[i];
    const auto* existing = current.find({input.source, input.signal});
    if (existing) input.epoch = existing->epoch;
  }
  JsonDocument document;
  document["v"] = 2;
  document["inputs"] = list;
  document["checksum"] = inputsChecksum(list);
  String encoded;
  if (!founderJson::writeBoundedObject(encoded, document, 512)) return false;
  const auto result = founderStorage::writeVerified(prefs, "inputs", encoded.c_str(), encoded.length());
  if (result == founderStorage::StorageWrite::Unverified) inputsOk = false;
  if (result != founderStorage::StorageWrite::Confirmed) return false;
  if (sending) finishSnapshot(false);
  if (!brokerDial.pending && mqtt.connected()) transport.stop();
  discardBrokerSession();
  founderMqttInputs::bank() = next;
  inputsOk = true;
  failureCooldownMs = 0;
  lastAttempt = millis() - RetryIntervalMs;
  return true;
}

static bool subscribeInputs() {
#ifdef GROVA_PAIRED_ACCESS
  return true;  // Unpaired sensor topics stay unsubscribed.
#else
  const auto& inputs = founderMqttInputs::bank();
  for (unsigned i = 0; i < inputs.count; ++i) {
    char topic[96];
    snprintf(topic, sizeof(topic), "%s%s", inputPrefix, inputs.entries[i].source + sizeof(founderMqttInputs::Prefix) - 1);
    if (!mqtt.subscribe(topic, 0)) return false;
  }
  return true;
#endif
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
  CheckedConfig checked{};
  Config& next = checked.value;
  next.version = 3;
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
#ifdef GROVA_PAIRED_ACCESS
  if (*next.host && !j["tls"].as<bool>()) return false;
#endif
  if ((!j["tls"].isUnbound() || tlsRecord) && !j["tls"].is<bool>()) return false;
  std::unique_ptr<char[]> nextTls;
  size_t bytes = sizeof(CheckedConfig);
  if (j["tls"].as<bool>()) {
    if (*next.host && !tlsHostname(next.host)) return false;
    const char* authority;
    if (j["tls_ca"].isUnbound() && tlsRecord) {
      authority = savedAuthority();
    } else {
      const auto ca = j["tls_ca"].as<JsonString>();
      if (ca.isNull() || ca.size() > MaxCaBytes || strlen(ca.c_str()) != ca.size() ||
          !BrokerTls::validAuthority(ca.c_str())) return false;
      authority = ca.c_str();
    }
    next.version = 4;
    const size_t caBytes = strlen(authority) + 1;
    bytes += caBytes;
    nextTls.reset(new (std::nothrow) char[bytes]);
    if (!nextTls) return false;
    memcpy(nextTls.get(), &next, sizeof(next));
    memcpy(nextTls.get() + sizeof(next), authority, caBytes);
  } else if (!j["tls_ca"].isUnbound()) return false;
  char* record = nextTls ? nextTls.get() : reinterpret_cast<char*>(&checked);
  const size_t payload = bytes - sizeof(uint32_t);
  const auto checksum = founderStorage::bytesChecksum(record, payload);
  memcpy(record + payload, &checksum, sizeof(checksum));
  const auto result = founderStorage::writeVerified(prefs, "config", record, bytes, true);
  if (result == founderStorage::StorageWrite::Unverified) configurationOk = false;
  if (result != founderStorage::StorageWrite::Confirmed) return false;
  if (sending) finishSnapshot(false);
  if (!brokerDial.pending && mqtt.connected()) {
    BrokerTransport::WritePass writePass(transport);
    if (!mqtt.publish((base + "/availability").c_str(), "offline", true)) {
      transport.stop();  // Keep the old broker's retained offline Will armed.
    } else {
      mqtt.disconnect();
    }
  }
  config = next;
  founderMqttInputs::bank().expire(0, millis());
  tlsRecord = std::move(nextTls);
  lastTlsResult = TlsResult::Ok;
  configurationOk = true;
  brokerLookup.usable = false;
  discardBrokerSession();
  trimDisabledBrokerBuffer();
  failureCooldownMs = 0;
  lastAttempt = millis() - RetryIntervalMs;
  return true;
}
void loop() {
  auto& inputs = founderMqttInputs::bank();
  if (inputs.count) {
    const bool online = connected() && wifiOTA_isConnected() && !wifiOTA_requiresSetup() && !wifiOTA_isTesting();
    inputs.expire(online ? getEpochSeconds() : 0, millis());
  }
  bool available = wifiOTA_isConnected() && !wifiOTA_requiresSetup() && !wifiOTA_isTesting();
#ifdef GROVA_PAIRED_ACCESS
  available = available && tlsRecord;  // Ignore inherited plaintext settings and drain any pending dial.
#endif
  if (!available) {
    if (sending) finishSnapshot(false);
    brokerLookup.usable = false;
    discardBrokerSession();
    if (!brokerDial.pending && mqtt.connected()) {
      transport.stop();  // A clean DISCONNECT would suppress the retained offline Will.
    }
    return;
  }
  if (sending) {
    advanceSnapshot();
    return;
  }
  const bool newSession = !connected();
  if (newSession) {
    virtualTelemetryPending = false;
    if (!prepareBrokerSession()) return;
  }
  BrokerTransport::WritePass writePass(transport);
  if (newSession) {
    if (!*commandTopic || !mqtt.subscribe(commandTopic, 0) || !subscribeInputs() ||
        !mqtt.publish((base + "/availability").c_str(), "online", true)) {
      incrementCounter(sessionSetupFailures);
      transport.stop();  // Leave the broker's offline Will armed.
      retryAfterFailure();
      return;
    }
    incrementCounter(sessionCount);
    failureCooldownMs = 0;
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
    inputs.expire(0, millis());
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
    j["tls"] = bool(tlsRecord);
    j["inputs_ok"] = inputsOk;
    j["input_drops"] = inputDrops;
    if (founderMqttInputs::bank().count) founderMqttInputs::appendReadings(j["inputs"].to<JsonArray>(), millis());
    if (tlsRecord) {
      j["tls_clock_ready"] = getEpochSeconds() != 0;
      j["tls_failures"] = tlsFailures;
      if (tlsMeasured) {
        j["last_tls_handshake_ms"] = lastTlsMs;
        j["max_tls_handshake_ms"] = maxTlsMs;
      }
      if (lastTlsResult != TlsResult::Ok) j["tls_last_error"] = tlsErrorName(lastTlsResult);
    }
    if (failureCooldownMs && !brokerDial.pending && !brokerLookup.pending) {
      const uint32_t elapsed = uint32_t(millis()) - lastAttempt;
      j["retry_remaining_ms"] = elapsed < failureCooldownMs ? failureCooldownMs - elapsed : 0;
    }
  }
  j["configured"] = *config.host != 0;
  j["settings_ok"] = configurationOk && inputsOk;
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
    if (includeBrokerDetails && tlsRecord) j["tls_handshake_pending"] = active && phase == DialPhase::Tls;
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
