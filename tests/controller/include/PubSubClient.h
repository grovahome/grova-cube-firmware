#pragma once

#include <Arduino.h>
#include <string>
#include <vector>

using byte = uint8_t;
constexpr uint16_t MQTT_MAX_PACKET_SIZE = 256;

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
inline void (*onConnect)() = nullptr;
inline void (*onService)() = nullptr;
inline uint32_t transportTimeoutSeconds = 0;
inline uint16_t protocolTimeoutSeconds = 0;
inline uint16_t bufferBytes = MQTT_MAX_PACKET_SIZE;
inline bool denyBufferGrowth = false;
}

class WiFiClient {
 public:
  void setTimeout(uint32_t seconds) { testMqtt::transportTimeoutSeconds = seconds; }
};

class PubSubClient {
 public:
  explicit PubSubClient(WiFiClient&) {}
  void setServer(const char*, uint16_t) {}
  bool setBufferSize(uint16_t size) {
    if (testMqtt::denyBufferGrowth && size > testMqtt::bufferBytes) return false;
    testMqtt::bufferBytes = size;
    return true;
  }
  uint16_t getBufferSize() const { return testMqtt::bufferBytes; }
  void setSocketTimeout(uint16_t seconds) { testMqtt::protocolTimeoutSeconds = seconds; }
  void setCallback(void (*)(char*, byte*, unsigned)) {}
  bool connected() const { return testMqtt::connected; }
  bool connect(const char*, const char*, const char*, const char*, uint8_t, bool, const char*) {
    if (testMqtt::onConnect) testMqtt::onConnect();
    return testMqtt::connected = testMqtt::connectSucceeds;
  }
  void disconnect() { testMqtt::connected = false; }
  void subscribe(const char*, uint8_t) {}
  void loop() { if (testMqtt::onService) testMqtt::onService(); }
  bool publish(const char* topic, const char* payload, bool retained) {
    testMqtt::published.push_back({topic, payload, retained});
    return true;
  }
};
