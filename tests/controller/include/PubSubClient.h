#pragma once

#include <Arduino.h>
#include <IPAddress.h>
#include <cassert>
#include <deque>
#include <string>
#include <vector>

using byte = uint8_t;
constexpr uint16_t MQTT_MAX_PACKET_SIZE = 256;
constexpr uint8_t MQTT_MAX_HEADER_SIZE = 5;

inline String operator+(String left, const char* right) {
  left += right;
  return left;
}

class WiFiClient;
namespace testMqtt {
struct Packet {
  std::string topic, payload;
  bool retained;
};
inline std::vector<Packet> published;
inline bool connected = false;
inline bool connectSucceeds = true;
inline bool subscribeSucceeds = true;
inline std::vector<std::string> subscriptions;
inline std::string willTopic, willPayload;
inline uint8_t willQos = 0, subscriptionQos = 0xff;
inline bool willRetained = false;
inline bool publishSucceeds = true;
inline bool exerciseSocket = false;
inline bool exerciseSubscribeSocket = false;
inline std::string publishBuffer;
inline unsigned transportStops = 0;
inline unsigned cleanDisconnects = 0;
inline unsigned disconnectCalls = 0;
inline unsigned connectCalls = 0;
inline unsigned tcpConnectCalls = 0;
inline bool tcpConnectSucceeds = true;
inline void (*onTcpConnect)() = nullptr;
inline uint32_t tcpAddress = 0;
inline uint16_t tcpPort = 0;
inline WiFiClient* transport = nullptr;
inline uint32_t serverAddress = 0;
inline uint16_t serverPort = 0;
inline void (*onConnect)() = nullptr;
inline void (*onService)() = nullptr;
inline void (*onPublish)(const char*) = nullptr;
inline void (*onMessage)(char*, byte*, unsigned) = nullptr;
inline std::deque<byte> inbound;
inline uint32_t transportTimeoutSeconds = 0;
inline uint16_t protocolTimeoutSeconds = 0;
inline uint16_t bufferBytes = MQTT_MAX_PACKET_SIZE;
inline bool denyBufferGrowth = false;
}

class WiFiClient {
 public:
  virtual ~WiFiClient() = default;
  virtual int connect(IPAddress address, uint16_t port) { return connect(address, port, 1000); }
  virtual int connect(const char*, uint16_t) { return 0; }
  int connect(IPAddress address, uint16_t port, int32_t timeoutMs) {
    ++testMqtt::tcpConnectCalls;
    testMqtt::tcpAddress = uint32_t(address);
    testMqtt::tcpPort = port;
    testMqtt::transportTimeoutSeconds = timeoutMs / 1000;
    if (testMqtt::onTcpConnect) testMqtt::onTcpConnect();
    return socketReady = testMqtt::tcpConnectSucceeds;
  }
  virtual int available() { return socketReady ? int(testMqtt::inbound.size()) : 0; }
  virtual int read() {
    if (testMqtt::inbound.empty()) return -1;
    const int value = testMqtt::inbound.front();
    testMqtt::inbound.pop_front();
    return value;
  }
  int read(uint8_t* bytes, size_t count) {
    size_t received = 0;
    for (; received < count && !testMqtt::inbound.empty(); ++received) {
      bytes[received] = testMqtt::inbound.front();
      testMqtt::inbound.pop_front();
    }
    return int(received);
  }
  virtual int fd() const { return socketReady ? 1 : -1; }
  virtual size_t write(uint8_t) { return 0; }
  virtual size_t write(const uint8_t*, size_t) { return 0; }
  void setTimeout(uint32_t seconds) { testMqtt::transportTimeoutSeconds = seconds; }
  virtual void stop() {
    socketReady = false;
    if (this == testMqtt::transport) {
      testMqtt::inbound.clear();
      ++testMqtt::transportStops;
      testMqtt::connected = false;
    }
  }
  bool socketReady = false;
};

class PubSubClient {
 public:
  explicit PubSubClient(WiFiClient& client) { testMqtt::transport = &client; }
  void setServer(IPAddress address, uint16_t port) {
    testMqtt::serverAddress = uint32_t(address);
    testMqtt::serverPort = port;
  }
  bool setBufferSize(uint16_t size) {
    if (testMqtt::denyBufferGrowth && size > testMqtt::bufferBytes) return false;
    testMqtt::bufferBytes = size;
    return true;
  }
  uint16_t getBufferSize() const { return testMqtt::bufferBytes; }
  void setSocketTimeout(uint16_t seconds) { testMqtt::protocolTimeoutSeconds = seconds; }
  void setCallback(void (*callback)(char*, byte*, unsigned)) { testMqtt::onMessage = callback; }
  bool connected() const { return testMqtt::connected; }
  bool connect(const char*, const char*, const char*, const char* topic, uint8_t qos, bool retained, const char* payload) {
    ++testMqtt::connectCalls;
    testMqtt::willTopic = topic;
    testMqtt::willPayload = payload;
    testMqtt::willQos = qos;
    testMqtt::willRetained = retained;
    if (!testMqtt::transport->socketReady &&
        !testMqtt::transport->connect(IPAddress{testMqtt::serverAddress}, testMqtt::serverPort)) return false;
    if (testMqtt::onConnect) testMqtt::onConnect();
    if (!testMqtt::connectSucceeds) testMqtt::transport->socketReady = false;
    return testMqtt::connected = testMqtt::connectSucceeds;
  }
  void disconnect() {
    ++testMqtt::disconnectCalls;
    if (testMqtt::exerciseSocket) {
      const uint8_t frame[] = {0xe0, 0};
      testMqtt::transport->write(frame, sizeof(frame));
    }
    if (connected()) ++testMqtt::cleanDisconnects;
    testMqtt::inbound.clear();
    testMqtt::connected = testMqtt::transport->socketReady = false;
  }
  bool subscribe(const char* topic, uint8_t qos) {
    testMqtt::subscriptions.emplace_back(topic);
    testMqtt::subscriptionQos = qos;
    if (testMqtt::exerciseSubscribeSocket && testMqtt::transport->write(uint8_t(0x82)) != 1) return false;
    return testMqtt::subscribeSucceeds;
  }
  void loop() {
    if (testMqtt::onService) testMqtt::onService();
    if (!testMqtt::transport->available()) return;
    const int header = testMqtt::transport->read();
    size_t length = 0;
    for (unsigned shift = 0; ; shift += 7) {
      const int digit = testMqtt::transport->read();
      assert(digit >= 0);
      length |= size_t(digit & 127) << shift;
      if (!(digit & 128)) break;
      assert(shift < 21);
    }
    std::vector<byte> packet;
    for (size_t i = 0; i < length; ++i) {
      const int value = testMqtt::transport->read();
      assert(value >= 0);
      packet.push_back(byte(value));
    }
    if ((header & 0xf0) != 0x30) return;
    const size_t topicSize = (size_t(packet[0]) << 8) | packet[1];
    const size_t payloadOffset = 2 + topicSize + ((header & 2) ? 2 : 0);
    std::string topic(packet.begin() + 2, packet.begin() + 2 + topicSize);
    testMqtt::onMessage(topic.data(), packet.data() + payloadOffset, length - payloadOffset);
  }
  bool publish(const char* topic, const char* payload, bool retained) {
    if (testMqtt::onPublish) testMqtt::onPublish(topic);
    if (!testMqtt::publishSucceeds ||
        MQTT_MAX_HEADER_SIZE + 2 + strlen(topic) + strlen(payload) > getBufferSize()) return false;
    if (testMqtt::exerciseSocket) {
      testMqtt::publishBuffer = payload;
      const auto& frame = testMqtt::publishBuffer;
      if (testMqtt::transport->write(reinterpret_cast<const uint8_t*>(frame.data()), frame.size()) != frame.size())
        return false;
    }
    testMqtt::published.push_back({topic, payload, retained});
    return true;
  }
};
