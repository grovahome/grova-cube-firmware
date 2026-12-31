#include "controller/build_profile.h"
#include <Arduino.h>

#include "controller/app.h"
#include "controller/devices.h"
#include "controller/display.h"
#include "controller/equipment.h"
#include "controller/event_log.h"
#include "controller/i2c_bus.h"
#include "controller/inputs.h"
#include "controller/led.h"
#include "controller/network.h"
#include "controller/outputs.h"
#include "controller/serial.h"
#include "controller/system_monitor.h"
#include "controller/web.h"
#include "modules/fan.h"
#include "modules/rest_mode.h"
#include "modules/signal_registry.h"
#include "modules/time_sync.h"
#include "modules/wifi_ota.h"
// Board 2 reached 540 bytes free with the original 8 KiB loop stack.
SET_LOOP_TASK_STACK_SIZE(10 * 1024)

extern "C" bool verifyRollbackLater() {
  return true;  // The Founder application confirms only after local initialization.
}

void setup() {
  founderApp::bootSafetyBegin(founderEvents::resetReasonName());  // Force GPIOs off and require release after every reboot.
  Serial.begin(115200);
  founderLed::begin();
  founderApp::settingsBegin();
  founderBus::begin();
  signalRegistry_begin();
  founderDevices::begin();
  founderInputs::begin();
  founderDisplay::begin();
  founderDisplay::loop(true);  // Show the first welcome frame before networking starts.
  wifiOTA_begin();
  time_begin();
  fan_begin();
  founderOutputs::begin();
  founderEquipment::begin();
  founderOutputs::interlock(true, wifiOTA_requiresSetup());
  founderNetwork::begin();
  founderWeb::begin();
  founderApp::finishBootAcceptance();
  founderMonitor::begin();
  Serial.println("GROVA Founder application / Rest / configurable devices");
}
void loop() {
  const uint32_t started = micros();
  uint32_t previous = started, slowestUs = 0;
  using founderApp::LoopStage;
  LoopStage slowest = LoopStage::Count;
  const auto stage = [&](LoopStage name) {
    const uint32_t now = micros();
    const uint32_t elapsed = now - previous;
    if (elapsed > slowestUs) {
      slowest = name;
      slowestUs = elapsed;
    }
    previous = now;
    founderApp::recordLoopStage(name, elapsed);
  };
  wifiOTA_loop();
  stage(LoopStage::WifiOta);
  bool setup = wifiOTA_requiresSetup() || wifiOTA_isTesting();
  if (setup || founderOutputs::inhibited()) {
    restMode_setEnabled(true, false);
  }
  founderOutputs::interlock(restMode_isEnabled(), setup);
  founderDevices::loop();
  stage(LoopStage::Sensors);
  time_loop();
  stage(LoopStage::Clock);
  auto input = founderInputs::poll();
  if (input.requestSetup) {
    founderApp::setRest(true);
    wifiOTA_requestSetup();
  }
  founderDisplay::navigate(input.turn, input.pressed, input.held);
  founderDisplay::loop();
  stage(LoopStage::DisplayInput);
  founderWeb::loop();
  stage(LoopStage::Web);
  founderSerial::loop();
  stage(LoopStage::Serial);
  founderNetwork::loop();
  stage(LoopStage::Mqtt);
  founderApp::loop();
  fan_loop();
  founderLed::loop();
  stage(LoopStage::Control);
  founderApp::recordLoopDuration(previous - started, slowest, slowestUs);
  founderMonitor::recordLoop(previous - started);
  delay(5);
}
