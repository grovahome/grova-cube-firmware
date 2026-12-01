#pragma once

#include <Arduino.h>
#include <string>
#include <vector>

using byte = uint8_t;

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
inline uint32_t transportTimeoutSeconds = 0;
inline uint16_t protocolTimeoutSeconds = 0;
}

class WiFiClient {
 public:
  void setTimeout(uint32_t seconds) { testMqtt::transportTimeoutSeconds = seconds; }
};

class PubSubClient {
 public:
  explicit PubSubClient(WiFiClient&) {}
  void setServer(const char*, uint16_t) {}
  void setBufferSize(uint16_t) {}
  void setSocketTimeout(uint16_t seconds) { testMqtt::protocolTimeoutSeconds = seconds; }
  void setCallback(void (*)(char*, byte*, unsigned)) {}
  bool connected() const { return testMqtt::connected; }
  bool connect(const char*, const char*, const char*, const char*, uint8_t, bool, const char*) {
    return testMqtt::connected = true;
  }
  void disconnect() { testMqtt::connected = false; }
  void subscribe(const char*, uint8_t) {}
  void loop() {}
  bool publish(const char* topic, const char* payload, bool retained) {
    testMqtt::published.push_back({topic, payload, retained});
    return true;
  }
};
