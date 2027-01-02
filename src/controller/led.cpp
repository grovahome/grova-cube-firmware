#include "controller/led.h"
#include <Arduino.h>
#include <cstring>
#include "boards/grova_core_s3.h"
#include "controller/led_policy.h"
#include "controller/app.h"
#include "controller/outputs.h"
#include "modules/rest_mode.h"
#include "modules/wifi_ota.h"
namespace founderLed {
static Policy policy;
static Color previous = {255, 255, 255};
static uint32_t frameAt = 0;
void begin() {
  previous = {255, 255, 255};
  frameAt = millis() - 100;
  neopixelWrite(founder::RGB_DATA, 0, 0, 0);
}
bool startTest() {
  if (!restMode_isEnabled()) return false;
  policy.startTest(millis());
  frameAt = millis() - 100;
  return true;
}
void loop() {
  const uint32_t now = millis();
  if (uint32_t(now - frameAt) < 100) return;
  frameAt = now;
  const bool direct = wifiOTA_directMode();
  const bool accessPoint = wifiOTA_setupActive();
  const bool connected = wifiOTA_isConnected() || (direct && accessPoint);
  const bool error = founderApp::hasFault() ||
      (!connected && strlen(wifiOTA_setupError()) != 0);
  const Color next = policy.color(now, {error, accessPoint && !direct, wifiOTA_isTesting(), connected});
  if (!same(previous, next)) {
    neopixelWrite(founder::RGB_DATA, next.r, next.g, next.b);
    previous = next;
  }
}
}  // namespace founderLed
