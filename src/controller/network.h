#pragma once
#include <Arduino.h>
#include <ArduinoJson.h>
namespace founderNetwork {
void begin();
void loop();
bool configure(JsonObjectConst object);
void appendStatus(JsonObject object, bool includeBrokerDetails);
bool connected();
}  // namespace founderNetwork
