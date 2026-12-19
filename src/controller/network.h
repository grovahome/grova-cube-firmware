#pragma once
#include <Arduino.h>
#include <ArduinoJson.h>
namespace founderNetwork {
void begin();
void loop();
bool configure(JsonObjectConst object);
bool configureInputs(JsonVariantConst list, JsonVariantConst expected = JsonVariantConst());
void appendStatus(JsonObject object, bool includeBrokerDetails);
bool connected();
}  // namespace founderNetwork
