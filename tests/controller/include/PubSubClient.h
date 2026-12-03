#pragma once

#include <Arduino.h>
#include <IPAddress.h>
#include <string>
#include <vector>

using byte = uint8_t;
constexpr uint16_t MQTT_MAX_PACKET_SIZE = 256;
constexpr uint8_t MQTT_MAX_HEADER_SIZE = 5;

inline String operator+(String left, const char* right) {
  left += right;
  return left;
}

namespace testMqtt {
struct Packet {
  std::string topic, payload;
  bool retained;
};
inline std::vector<Packet> published;
inline bool connected = false;
inline bool connectSucceeds = true;
inline bool subscribeSucceeds = true;
inline bool publishSucceeds = true;
inline unsigned transportStops = 0;
inline unsigned connectCalls = 0;
inline uint32_t serverAddress = 0;
inline uint16_t serverPort = 0;
inline void (*onConnect)() = nullptr;
inline void (*onService)() = nullptr;
inline void (*onPublish)(const char*) = nullptr;
inline void (*onMessage)(char*, byte*, unsigned) = nullptr;
inline int incomingHeader = -1;
inline std::string incomingPayload;
inline bool deliverPublish = false;
inline uint32_t transportTimeoutSeconds = 0;
inline uint16_t protocolTimeoutSeconds = 0;
inline uint16_t bufferBytes = MQTT_MAX_PACKET_SIZE;
inline bool denyBufferGrowth = false;
}

class WiFiClient {
 public:
  virtual ~WiFiClient() = default;
  virtual int available() { return testMqtt::connected ? 1 : 0; }
  virtual int read() { return testMqtt::incomingHeader; }
  virtual int fd() const { return testMqtt::connected ? 1 : -1; }
  virtual size_t write(uint8_t) { return 0; }
  virtual size_t write(const uint8_t*, size_t) { return 0; }
  void setTimeout(uint32_t seconds) { testMqtt::transportTimeoutSeconds = seconds; }
  void stop() {
    ++testMqtt::transportStops;
    testMqtt::connected = false;
  }
};

namespace testMqtt {
inline WiFiClient* transport = nullptr;
}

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
  bool connect(const char*, const char*, const char*, const char*, uint8_t, bool, const char*) {
    ++testMqtt::connectCalls;
    if (testMqtt::onConnect) testMqtt::onConnect();
    return testMqtt::connected = testMqtt::connectSucceeds;
  }
  void disconnect() { testMqtt::connected = false; }
  bool subscribe(const char*, uint8_t) { return testMqtt::subscribeSucceeds; }
  void loop() {
    if (testMqtt::onService) testMqtt::onService();
    if (testMqtt::deliverPublish) {
      testMqtt::deliverPublish = false;
      testMqtt::transport->read();
      char topic[] = "grova/v1/cubes/grova-core-test/command";
      auto& payload = testMqtt::incomingPayload;
      testMqtt::onMessage(topic, reinterpret_cast<byte*>(payload.data()), payload.size());
    }
  }
  bool publish(const char* topic, const char* payload, bool retained) {
    if (testMqtt::onPublish) testMqtt::onPublish(topic);
    if (!testMqtt::publishSucceeds ||
        MQTT_MAX_HEADER_SIZE + 2 + strlen(topic) + strlen(payload) > getBufferSize()) return false;
    testMqtt::published.push_back({topic, payload, retained});
    return true;
  }
};
