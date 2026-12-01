#include <PubSubClient.h>
#include <cassert>
#include <iostream>

#include "controller/app.h"
#include "controller/network.h"
#include "controller/virtual_sensors.h"

static uint32_t uptime = 0;
static bool wifiConnected = true;
static bool snapshotReady = true;
unsigned long millis() { return uptime; }
bool wifiOTA_isConnected() { return wifiConnected; }
bool wifiOTA_requiresSetup() { return false; }
bool wifiOTA_isTesting() { return false; }

namespace founderApp {
const char* deviceId() { return "grova-core-test"; }
String status() { return R"({"status":"ok"})"; }
bool command(const String&, String&, bool) { return false; }
}

namespace founderVirtualSensors {
bool telemetry(String& output) {
  output = R"({"version":1,"items":[]})";
  return snapshotReady;
}
}

int main() {
  founderNetwork::begin();
  assert(testMqtt::transportTimeoutSeconds == 1);
  assert(testMqtt::protocolTimeoutSeconds == 1);
  founderNetwork::loop();
  assert(testMqtt::bufferBytes == MQTT_MAX_PACKET_SIZE);
  assert(testMqtt::published.empty());
  JsonDocument config;
  config["host"] = "broker";
  config["port"] = 1883;
  config["user"] = "";
  config["password"] = "";
  assert(founderNetwork::configure(config.as<JsonObjectConst>()));
  founderNetwork::loop();
  assert(testMqtt::bufferBytes == 32768);
  const auto& packets = testMqtt::published;
  assert(packets.size() == 3);
  assert(packets[0].topic == "grova/v1/cubes/grova-core-test/availability" && packets[0].retained);
  assert(packets[1].topic == "grova/v1/cubes/grova-core-test/telemetry" && !packets[1].retained);
  assert(packets[2].topic == "grova/v1/cubes/grova-core-test/virtual-signals" && !packets[2].retained);
  assert(packets[2].payload == R"({"version":1,"items":[]})");
  uptime = 9999;
  founderNetwork::loop();
  assert(packets.size() == 3);
  uptime = 10000;
  snapshotReady = false;
  founderNetwork::loop();
  assert(packets.size() == 4 && packets.back().topic == packets[1].topic);
  uptime = 20000;
  snapshotReady = true;
  wifiConnected = false;
  founderNetwork::loop();
  assert(!founderNetwork::connected() && packets.size() == 4);
  wifiConnected = true;
  uptime = 30000;
  founderNetwork::loop();
  assert(packets.size() == 7 && packets.back().topic == packets[2].topic);

  config["host"] = "";
  assert(founderNetwork::configure(config.as<JsonObjectConst>()));
  assert(!founderNetwork::connected());
  assert(testMqtt::bufferBytes == MQTT_MAX_PACKET_SIZE);
  const size_t packetsAfterDisable = packets.size();

  config["host"] = "broker";
  assert(founderNetwork::configure(config.as<JsonObjectConst>()));
  testMqtt::denyBufferGrowth = true;
  founderNetwork::loop();
  assert(!founderNetwork::connected() && testMqtt::bufferBytes == MQTT_MAX_PACKET_SIZE);
  assert(packets.size() == packetsAfterDisable);
  testMqtt::denyBufferGrowth = false;
  uptime = 59999;
  founderNetwork::loop();
  assert(!founderNetwork::connected());
  uptime = 60000;
  founderNetwork::loop();
  assert(founderNetwork::connected() && testMqtt::bufferBytes == 32768);
  std::cout << "Founder MQTT: controller topic, cadence, non-retained snapshot and reconnect passed\n";
}
