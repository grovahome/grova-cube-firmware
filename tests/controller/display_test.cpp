#include "drivers/ssd1317.h"
#include "controller/app.h"
#include "controller/display.h"

#include <Adafruit_GFX.h>
#include <Arduino.h>
#include <Wire.h>
#include <esp_timer.h>
#include <algorithm>
#include <array>

#include <cassert>
#include <Preferences.h>
#include <iostream>

#include "controller/boot_animation.h"
#include "controller/clock.h"
#include "controller/equipment.h"
#include "controller/i2c_bus.h"
#include "controller/output_test.h"
#include "modules/signal_registry.h"
#include "controller/outputs.h"
#include "controller/virtual_sensors.h"
static unsigned long now = 100;
unsigned long millis() {
  return now;
}
void delay(unsigned long ms) {
  now += ms;
}
static bool paused = true;
static unsigned commands = 0;
static founderClock::CalendarTime shownCalendar, actionCalendar;
static unsigned clockReads = 0;
founderClock::CalendarTime founderClock::calendar() {
  ++clockReads;
  return shownCalendar;
}
static grovaClimate::AirValues preview;
static unsigned savedClimatePages = 0;
static bool namedDetailsAvailable = true;
namespace founderVirtualSensors {
static uint32_t revision = 0;
uint32_t localRevision() { return revision; }
unsigned namedCount() { return savedClimatePages; }
const char* readClimatePage(unsigned index, grovaClimate::AirValues& values,
                            LeafAndCondensation* detail) {
  if (index >= savedClimatePages) return nullptr;
  values = {};
  if (detail) *detail = namedDetailsAvailable ? LeafAndCondensation{0.85f, -1.5f, true}
                                              : LeafAndCondensation{NAN, NAN, true};
  values.vpdKpa = 1.34f;
  values.saturationKpa = 2.51f;
  values.vaporKpa = 1.17f;
  values.dewPointC = 12.3f;
  return "Greenhouse";
}
}
namespace founderApp {
static unsigned measuredFrames = 0;
static uint32_t measuredRenderUs = 0, measuredFlushUs = 0;
static bool measuredFlushOk = false;
static uint8_t faults = 0;
static uint32_t generation = 0;
uint32_t operationGeneration() { return generation; }
uint8_t activeFaultMask() { return faults; }
bool hasFault() { return activeFaultMask() != 0; }
void recordOledFrame(uint32_t renderUs, uint32_t flushUs, bool flushOk) {
  ++measuredFrames;
  measuredRenderUs = renderUs;
  measuredFlushUs = flushUs;
  measuredFlushOk = flushOk;
}
grovaClimate::AirValues climatePreviewValues() { return preview; }
bool setRest(bool enabled) {
  ++commands;
  ++generation;
  paused = enabled;
  return true;
}
const char* deviceId() {
  return "grova-test";
}
}  // namespace founderApp
bool restMode_isEnabled() {
  return paused;
}
static bool setupRequired = false, wifiTesting = false;
bool founderApp::canResume() {
  return !founderOutputTest::running() && !setupRequired && !wifiTesting;
}
bool wifiOTA_requiresSetup() {
  return setupRequired;
}
bool wifiOTA_isTesting() {
  return wifiTesting;
}
namespace founderEquipment {
static uint32_t configRevision = 1;
static unsigned lightLevel = 0, overrideSeconds = 0;
static LocalMode mode = LocalMode::Scheduled;
static bool timed = false;
bool settingsReady() {
  return true;
}
uint32_t localRevision() {
  return configRevision;
}
bool localDevice(unsigned index, LocalDevice& device) {
  if (index != 0) return false;
  device = {"Grow Light", mode, timed, false, lightLevel, overrideSeconds};
  return true;
}
bool canSetLocalLevel(unsigned index, const LocalDevice& device) {
  return !paused && !setupRequired && !wifiTesting && index == 0 && !device.timed;
}
bool setLocalLevel(unsigned index, unsigned percent) {
  ++commands;
  if (index != 0 || paused) return false;
  lightLevel = percent;
  if (mode != LocalMode::Manual) overrideSeconds = 900;
  return true;
}
bool stopLocalTimed(unsigned) {
  ++commands;
  assert(timed && mode == LocalMode::Manual);
  lightLevel = 0;
  return true;
}
bool cancelLocalOverride(unsigned) {
  ++commands;
  overrideSeconds = 0;
  return true;
}
NextAction nextAction(const founderClock::CalendarTime& calendar, JsonObject) {
  actionCalendar = calendar;
  NextAction action;
  if (!paused && calendar.epoch) {
    action.name = "Grow Light";
    action.minute = 720;
  }
  return action;
}
}  // namespace founderEquipment
static unsigned simulatedPort = 7, simulatedPercent = 0;
static bool portAssigned = false;
bool fan_startTest(int fan, int percent) {
  ++commands;
  simulatedPort = 4 + fan;
  simulatedPercent = percent;
  return true;
}
bool fan_testing() {
  return simulatedPort == 5 || simulatedPort == 6;
}
bool fan_setTestLevel(int percent) {
  assert(fan_testing());
  simulatedPercent = percent;
  return true;
}
void fan_stopTest() {
  simulatedPort = 7;
  simulatedPercent = 0;
}
static bool setupActive = true;
static bool directMode = false;
bool wifiOTA_directMode() { return directMode; }
bool wifiOTA_setupActive() {
  return setupActive;
}
namespace founderOutputs {
float applied(unsigned channel) {
  return channel == simulatedPort ? simulatedPercent : 0;
}
bool assigned(unsigned channel) {
  return channel == 0 && portAssigned;
}
bool ready() {
  return true;
}
bool inhibited() {
  return false;
}
bool startTest(unsigned channel, unsigned percent, unsigned duration) {
  ++commands;
  assert(duration == founderOutputTest::DurationMs);
  assert(!assigned(channel));
  simulatedPort = channel;
  simulatedPercent = percent;
  return true;
}
bool testing() {
  return simulatedPort < 5;
}
bool setTestLevel(unsigned percent) {
  if (simulatedPort < 3 || simulatedPort >= 5) {
    return false;
  }
  simulatedPercent = percent;
  return true;
}
void stopTest() {
  simulatedPort = 7;
  simulatedPercent = 0;
}
}  // namespace founderOutputs
const char* wifiOTA_setupSSID() {
  return "GROVA-test";
}
const char* wifiOTA_setupPassword() {
  return "test-only";
}
const char* wifiOTA_setupIP() {
  return "192.168.4.1";
}
const char* wifiOTA_setupState() {
  return "AP_READY";
}
bool wifiOTA_isConnected() {
  return false;
}
const char* wifiOTA_getIP() {
  return "0.0.0.0";
}
int getFanPercent() {
  return 0;
}
int getFan2Percent() {
  return 0;
}
int getFanRPM() {
  return 0;
}
int getFan2RPM() {
  return 0;
}
const char* fan_getTachoStatusName() {
  return "OK";
}
bool rtc_hasValidTime() {
  return false;
}
const char* time_getSourceName() {
  return "NONE";
}
static void checkPageBudget(GrovaOledProfile profile, unsigned pages, unsigned columns) {
  using Flush = GrovaSSD1317::Flush;
  TwoWire bus;
  GrovaSSD1317 panel(bus);
  assert(panel.begin(0x3C, 0, profile));
  panel.fillScreen(1);
  auto bytes = bus.oledBytes;
  assert(panel.flush(2) == Flush::Pending);
  assert(bus.oledBytes - bytes == 2 * columns);
  bus.failOledData = true;
  bytes = bus.oledBytes;
  assert(panel.flush(2) == Flush::Failed);
  assert(bus.oledBytes == bytes);
  bus.failOledData = false;
  for (unsigned page = 2; page <= pages; page += 2) {
    bytes = bus.oledBytes;
    assert(panel.flush(2) == (page == pages ? Flush::Complete : Flush::Pending));
    assert(bus.oledBytes - bytes == 2 * columns);
  }
  bytes = bus.oledBytes;
  assert(panel.flush(2) == Flush::Complete && bus.oledBytes == bytes);
}

static void clearPreparedPanel(unsigned columns) {
  for (unsigned sent = 0; sent < 1024; sent += 2 * columns) {
    const auto bytes = Wire.oledBytes;
    founderDisplay::loop();
    assert(Wire.oledBytes - bytes == 2 * columns);
    assert(!Wire.oledPowered && !founderDisplay::present());
  }
}

static void waitForText() {
  for (unsigned step = 0; step < 8 && testGraphics::lines.empty(); ++step) {
    founderDisplay::loop();
  }
}

static void frame(unsigned elapsed = 0, int turn = 0, bool press = false, bool hold = false) {
  now += elapsed;
  testGraphics::lines.clear();
  founderDisplay::navigate(turn, press, hold);
  // Drain even the 16-page panel without advancing the simulated clock.
  for (unsigned i = 0; i < 9; ++i) founderDisplay::loop();
}

static bool shows(const char* label) {
  return testGraphics::lines.find(label) != std::string::npos;
}

static void startPanel(uint8_t idle) {
  testNvs::data["founder-oled/idle-v2"] = {idle, static_cast<uint8_t>(~idle)};
  founderDisplay::begin();
  founderDisplay::loop(true);
  frame(5000);
}

static void warningWake() {
  const auto before = commands;
  const auto writes = testNvs::writeAttempts;
  auto& faults = founderApp::faults;
  for (uint8_t mode : {0, 1}) {
    const auto sleeping = [mode] {
      assert(Wire.oledPowered == (mode == 1) && testGraphics::lines.empty());
    };
    const auto overlap = [&] {
      now = UINT32_MAX - 125000U;  // millis() wraps during the overlap.
      faults = 0;
      startPanel(mode);
      frame(60000);
      sleeping();
      faults = 1;
      frame(250);
      assert(shows("Warning"));
      faults = 3;
      frame(59000);
      assert(shows("Warning"));
    };

    overlap();
    faults = 1;  // The second fault clears before the first minute ends.
    frame(500);
    assert(shows("Warning"));
    frame(500);
    sleeping();  // The first fault still expires at 60 s.

    overlap();
    faults = 2;  // The second fault gets its own full minute.
    frame(1000);
    assert(shows("Warning"));
    frame(58750);
    assert(shows("Warning"));
    frame(250);
    sleeping();
    faults = 0;

    now = UINT32_MAX - 90000U;
    startPanel(mode);
    frame(60000);
    sleeping();
    faults = 1;
    frame(250);
    assert(Wire.oledPowered && shows("Warning") && shows("PAUSED"));
    for (int i = 0; i < 59; ++i) frame(1000);
    assert(shows("Warning"));
    frame(1000);
    sleeping();
    frame(60000);
    sleeping();  // Unchanged fault, including across millis rollover.
    faults = 3;
    frame(250);
    assert(shows("Warning"));  // Another active fault alongside the first.
    faults = 1;
    frame(250);
    sleeping();
    faults = 0;
    frame(250);
    sleeping();
    faults = 1;
    frame(250);
    assert(shows("Warning"));
    frame(0, mode, !mode);
    assert(shows("Press: Menu") && !shows("Warning"));
    frame(60000);
    sleeping();
    faults = 0;
    frame(250);
    sleeping();
    frame(0, 0, true);
    faults = 1;
    frame(500);
    assert(shows("Press: Menu"));
    frame(60000);
    sleeping();  // Already active before sleep.
    faults = 0;
  }
  startPanel(2);
  faults = 1;
  frame(60000);
  assert(shows("Press: Menu") && !shows("Warning"));
  Wire.oled = false;
  startPanel(0);
  const auto bytes = Wire.oledBytes;
  faults = 0;
  frame(60000);
  faults = 1;
  frame(10000);
  assert(!founderDisplay::present() && Wire.oledBytes == bytes);
  Wire.oled = true;
  faults = 0;
  assert(commands == before && paused && simulatedPort == 7 && testNvs::writeAttempts == writes);
}

static void saverBounds() {
  for (unsigned rotation : {0, 1, 2, 3}) {
    const bool portrait = rotation % 2;
    assert(founderDisplay::configure(rotation, portrait ? 96 : 80, portrait ? "sh1107" : "ssd1317"));
    startPanel(1);
    frame(0, 0, false, true);
    frame(60000);
    // The fake canvas asserts every pixel lies inside the rotated panel.
    // Sample both turning points and each return to the starting edge.
    const unsigned right = 85 * (portrait ? 64 - 29 : 128 - 58);
    const unsigned bottom = 112 * (portrait ? 128 - 7 : 64 - 14);
    std::array<unsigned, 4> edges{right, bottom, 2 * right, 2 * bottom};
    std::sort(edges.begin(), edges.end());
    unsigned elapsed = 0;
    for (const unsigned edge : edges) {
      const auto bytes = Wire.oledBytes;
      frame(edge - elapsed);
      assert(Wire.oledPowered && Wire.oledBytes > bytes && testGraphics::lines.empty());
      elapsed = edge;
    }
  }
}

enum class Action { Resume, Pause, Manual, Override, Auto, StopManual, StopAutomatic, Test };

static void stage(Action action, uint8_t idle = 2, int port = 1) {
  using namespace founderEquipment;
  timed = action == Action::StopManual || action == Action::StopAutomatic;
  mode = action == Action::Manual || action == Action::StopManual ? LocalMode::Manual : LocalMode::Scheduled;
  lightLevel = timed ? 100 : 0;
  overrideSeconds = action == Action::Auto ? 600 : 0;
  paused = action == Action::Resume || action == Action::Test;
  startPanel(idle);
  frame(0, 0, true);
  if (action == Action::Resume || action == Action::Pause) {
    frame(0, 1, true);
    frame(0, 1, true);
    assert(shows("Cancel"));
    frame(0, paused ? 3 : 2);
    assert(shows("Confirm"));
  } else if (action == Action::Test) {
    frame(0, 4, true);
    frame(0, 1, true);
    frame(0, port, true);
    frame(0, 1);
    assert(shows("Press Run"));
  } else {
    frame(0, 2, true);
    frame(0, 1, true);
    if (action != Action::Auto) frame(0, 1);
    assert(shows(timed ? "Press Stop" : action == Action::Auto ? "Press Auto" : "Press Save"));
  }
}

static void confirmations() {
  using namespace founderEquipment;
  enum class Abort { Hold, Timeout, Mode, Generation, Revision, Setup, WakePress, WakeTurn, PanelLost };
  const auto writes = testNvs::writeAttempts;
  for (auto action : {Action::Resume, Action::Pause, Action::Manual, Action::Override, Action::Auto,
                      Action::StopManual, Action::StopAutomatic, Action::Test}) {
    const unsigned before = commands;
    for (auto reason : {Abort::Hold, Abort::Timeout, Abort::Mode, Abort::Generation,
                        Abort::Revision, Abort::Setup, Abort::WakePress, Abort::WakeTurn, Abort::PanelLost}) {
      stage(action, reason == Abort::WakePress ? 0 : reason == Abort::WakeTurn ? 1 : 2);
      switch (reason) {
        case Abort::Hold: frame(0, 0, false, true); break;
        case Abort::Timeout: now += 60000; break;  // Always On, input before the next display pass.
        case Abort::Mode: paused = !paused; break;
        case Abort::Generation: founderApp::generation += 2; break;  // Back in the original mode.
        case Abort::Revision: ++configRevision; break;
        case Abort::PanelLost:
          Wire.oled = false;
          frame(500);
          assert(!founderDisplay::present());
          Wire.oled = true;
          break;
        case Abort::Setup:
          setupActive = true;
          frame(500);
          setupActive = false;
          break;
        case Abort::WakePress:
        case Abort::WakeTurn:
          frame(60000);
          founderApp::faults = 1;
          frame(250);
          assert(shows("Warning"));
          frame(0, reason == Abort::WakeTurn, reason == Abort::WakePress);
          founderApp::faults = 0;
          break;
      }
      frame(0, 0, true);
      frame(0, 0, true);
      assert(commands == before && simulatedPort == 7 && testNvs::writeAttempts == writes);
    }

    stage(action);
    founderDisplay::navigate(0, true);
    assert(commands == before + 1);
    founderDisplay::navigate(0, true);  // Same press again before the next prompt is drawn.
    assert(commands == before + 1);
    switch (action) {
      case Action::Resume: assert(!paused); break;
      case Action::Pause:
      case Action::StopAutomatic: assert(paused); break;
      case Action::Manual: assert(lightLevel == 100 && !overrideSeconds); break;
      case Action::Override: assert(lightLevel == 100 && overrideSeconds == 900); break;
      case Action::Auto: assert(!overrideSeconds); break;
      case Action::StopManual: assert(!lightLevel && !paused); break;
      case Action::Test: assert(simulatedPort == 7); break;  // Immediate stop stays available.
    }
  }

  const unsigned before = commands;
  // Neither an input combining selection and press nor a second input before
  // the new frame has been transferred can confirm the new selection.
  for (auto action : {Action::Resume, Action::Pause, Action::Manual, Action::Override, Action::Test}) {
    stage(action);
    frame(0, -1);
    founderDisplay::navigate(1, true);
    founderDisplay::navigate(0, true);
    assert(commands == before);
  }
  stage(Action::Test);
  frame(0, -1);
  founderDisplay::navigate(1, false);
  Wire.oled = false;
  frame(500);
  founderDisplay::navigate(0, true);
  assert(!founderDisplay::present() && commands == before);
  Wire.oled = true;
  stage(Action::Resume);
  frame(0, -3);
  frame(0, 0, true);  // Cancel.
  frame(0, 0, true);
  stage(Action::Resume);
  ++founderVirtualSensors::revision;
  frame(0, 0, true);
  stage(Action::Override);
  mode = LocalMode::Manual;
  frame(0, 0, true);
  stage(Action::Auto);
  frame(0, 1);  // Adjust an override that expires before Save.
  overrideSeconds = 0;
  frame(0, 0, true);
  stage(Action::Test);
  portAssigned = true;
  frame(500);
  portAssigned = false;
  frame(0, 0, true);
  assert(commands == before);
  stage(Action::Test);
  frame(0, 0, true);
  assert(simulatedPort == 0);
  frame(founderOutputTest::DurationMs);
  frame(0, 0, true);
  assert(commands == before + 1 && simulatedPort == 7);

  for (bool press : {true, false}) {
    stage(Action::Test, 2, 6);
    frame(0, 0, true);
    ++configRevision;
    frame(0, 1);
    assert(simulatedPort == 5 && simulatedPercent == 10);  // No adjustment under a new revision.
    frame(0, press ? 0 : -1, press);
    assert(simulatedPort == 7);  // Press and turn to zero both stop immediately.
  }
  assert(commands == before + 3);
}

int main() {
  checkPageBudget(GrovaOledProfile::Sh1107, 16, 64);
  checkPageBudget(GrovaOledProfile::Ssd1317, 8, 128);
  {
    GrovaSSD1317 panel;
    assert(panel.begin(0x3C, 96, GrovaOledProfile::Sh1107));
    const auto first = Wire.oledBytes;
    const auto firstWrites = Wire.oledDataWrites;
    assert(first == 1024 && firstWrites == 16);
    assert(panel.display() && Wire.oledBytes == first);
    panel.drawPixel(0, 0, 1);
    assert(panel.display() && Wire.oledBytes == first + 1);
    assert(Wire.oledDataWrites == firstWrites + 1);
    // Raw canvas pixel (0, 0) maps to native SH1107 page zero, column 63.
    assert((Wire.oledPosition == std::array<uint8_t, 3>{0xB0, 0x0F, 0x13}));
    assert(Wire.tx.size() == 2 && Wire.tx[1] == 0x01);
    panel.drawPixel(1, 0, 1);
    Wire.failOledData = true;
    assert(!panel.display());
    Wire.failOledData = false;
    assert(panel.display() && Wire.oledBytes == first + 1 + 1024);
  }
  founderBus::begin();
  founderDisplay::begin();
  founderDisplay::loop(true);
  assert(founderDisplay::present());
  assert(testGraphics::textCalls == 0);
  assert(founderApp::measuredFrames == 1 && founderApp::measuredFlushOk);
  const auto bytes = Wire.oledBytes;
  const auto writes = Wire.oledDataWrites;
  now += 50;
  founderDisplay::loop();
  assert(Wire.oledBytes == bytes);
  assert(founderApp::measuredFrames == 1);
  now += 50;
  founderDisplay::navigate(0, false);
  simulatedTimerOffsetUs = int64_t(UINT32_MAX) - esp_timer_get_time() - 10;
  testGraphics::onFillScreen = [] { simulatedTimerOffsetUs += 23; };
  Wire.onOledDataWrite = [] { simulatedTimerOffsetUs += 37; };
  founderDisplay::loop();
  testGraphics::onFillScreen = nullptr;
  Wire.onOledDataWrite = nullptr;
  simulatedTimerOffsetUs = 0;
  assert(Wire.oledBytes > bytes && testGraphics::textCalls == 0);
  assert(founderApp::measuredFrames == 2 && founderApp::measuredFlushOk);
  assert(founderApp::measuredRenderUs == 23);
  assert(founderApp::measuredFlushUs == 37 * (Wire.oledDataWrites - writes));
  now += 1300;
  founderDisplay::loop();
  unsigned slices = 0;
  for (unsigned step = 0; step < 4; ++step) {
    const auto before = Wire.oledDataWrites;
    founderDisplay::loop();
    assert(Wire.oledDataWrites - before <= 4);  // Two 128-byte pages, two chunks each.
    slices += Wire.oledDataWrites > before;
  }
  assert(slices > 0 && founderApp::measuredRenderUs == 0);
  now += founderBoot::DurationMs;
  founderDisplay::loop();
  assert(testGraphics::lines.find("GROVA Wi-Fi Setup") != std::string::npos);
  testGraphics::textCalls = 0;
  Wire.oled = false;
  const auto frames = founderApp::measuredFrames;
  now += 500;
  founderDisplay::loop();
  assert(!founderDisplay::present());
  assert(founderApp::measuredFrames == frames);
  Wire.oled = true;
  now += 10000;
  const auto hotPlugAt = now;
  founderDisplay::loop();
  assert(now == hotPlugAt && !founderDisplay::present());
  clearPreparedPanel(128);
  now += 99;
  founderDisplay::loop();
  assert(!founderDisplay::present());
  now += 1;
  founderDisplay::loop();
  assert(founderDisplay::present() && testGraphics::textCalls > 0);  // No replay after hot-plug.
  founderDisplay::begin();
  testGraphics::textCalls = 0;
  founderDisplay::loop(true);
  assert(testGraphics::textCalls == 0);
  directMode = true;
  founderDisplay::navigate(1, false);
  founderDisplay::loop();
  assert(testGraphics::lines.find("Press: Menu") != std::string::npos);
  assert(testGraphics::lines.find("--:--") != std::string::npos);
  const unsigned beforeClock = clockReads;
  paused = false;
  shownCalendar.epoch = 1800000000;
  shownCalendar.minute = 719;
  shownCalendar.dayKey = 2026010;
  testGraphics::lines.clear();
  now += 500;
  waitForText();
  assert(clockReads == beforeClock + 1);
  assert(actionCalendar.epoch == shownCalendar.epoch && actionCalendar.minute == 719 &&
         actionCalendar.dayKey == shownCalendar.dayKey);
  assert(testGraphics::lines.find("11:59") != std::string::npos);
  assert(testGraphics::lines.find("12:00 Off Grow Light") != std::string::npos);
  paused = true;
  shownCalendar = {};
  auto completeStartup = [] {
    clearPreparedPanel(std::string(founderDisplay::controller()) == "SH1107" ? 64 : 128);
    now += GrovaSSD1317::PowerOnDelayMs;
    founderDisplay::loop();
    assert(founderDisplay::present());
  };
  auto finishReconfiguration = [&] {
    const auto startedAt = now;
    founderDisplay::loop();
    assert(now == startedAt && !founderDisplay::present());
    completeStartup();
  };
  auto check = [&](int turn, bool pressed, const char* expected) {
    testGraphics::lines.clear();
    founderDisplay::navigate(turn, pressed);
    founderDisplay::loop();
    if (!founderDisplay::present()) completeStartup();
    waitForText();
    for (unsigned step = 0; step < 8; ++step) founderDisplay::loop();
    if (testGraphics::lines.find(expected) == std::string::npos) {
      std::cerr << "Expected OLED text: " << expected << "\nFrame: " << testGraphics::lines << "\n";
      assert(false);
    }
  };
  check(0, true, "Turn/Press  Hold:Home");
  check(3, true, "Network");
  check(3, true, "192.168.4.1");
  assert(testGraphics::lines.find("GROVA-test") != std::string::npos);
  assert(testGraphics::lines.find("test-only") != std::string::npos);
  assert(testGraphics::lines.find("Direct AP") != std::string::npos);
  directMode = setupActive = false;
  founderDisplay::navigate(0, false, true);
  check(0, true, "Turn/Press  Hold:Home");
  check(0, true, "Temperature");
  check(0, true, "Turn/Press  Hold:Home");
  check(-2, true, "Output Test");   // Service.
  check(2, true, "0-10V 2");
  check(0, true, "Output Test");
  check(-2, true, "Turn/Press  Hold:Home");
  check(1, true, "Press: Menu");
  check(0, true, "Back to Home");
  check(0, true, "Temperature");
  testGraphics::lines.clear();
  founderDisplay::navigate(0, false, true);
  founderDisplay::loop();
  waitForText();
  assert(testGraphics::lines.find("Press: Menu") != std::string::npos);
  assert(founderDisplay::configure(1, 80));
  testGraphics::textCalls = 0;
  now += 500;
  finishReconfiguration();
  assert(testGraphics::textCalls > 0);  // Rotation setting must not replay welcome.
  assert(!founderDisplay::selectController("unknown"));
  assert(founderDisplay::selectController("ssd1306"));
  assert(std::string(founderDisplay::controller()) == "SSD1306");
  assert(founderDisplay::offset() == 0);
  assert(!founderDisplay::configure(0, 80));
  finishReconfiguration();
  assert(founderDisplay::present());
  founderDisplay::begin();
  assert(std::string(founderDisplay::controller()) == "SSD1306");
  assert(founderDisplay::rotation() == 1 && founderDisplay::offset() == 0);
  assert(founderDisplay::selectController("ssd1317"));
  assert(founderDisplay::offset() == 80);
  assert(founderDisplay::configure(2, 0, "ssd1312"));
  assert(std::string(founderDisplay::controller()) == "SSD1312");
  assert(!founderDisplay::configure(2, 64, "ssd1312"));
  founderDisplay::begin();
  assert(std::string(founderDisplay::controller()) == "SSD1312");
  assert(founderDisplay::rotation() == 2 && founderDisplay::offset() == 0);
  founderDisplay::loop(true);
  assert(founderDisplay::present());
  assert(founderDisplay::selectController("sh1107"));
  assert(founderDisplay::offset() == 96);
  assert(!founderDisplay::configure(2, 128));
  founderDisplay::begin();
  assert(std::string(founderDisplay::controller()) == "SH1107");
  assert(founderDisplay::rotation() == 2 && founderDisplay::offset() == 96);
  founderDisplay::loop(true);
  assert(founderDisplay::present());
  check(0, true, "Press: Menu");  // Dismiss the welcome.
  signalRegistry_publish(SIGNAL_CLIMATE_TEMPERATURE_C, 23, "SHT4x@ch3/0x44");
  check(0, true, "Climate");
  check(0, true, "SHT4x / Port 3");
  assert(testGraphics::lines.find("-- kPa") != std::string::npos);
  preview.vpdKpa = 1.25f;
  preview.dewPointC = 9.3f;
  preview.absoluteHumidityGm3 = 8.6f;
  preview.wetBulbEstimatedC = 13.7f;
  now += 4500;
  testGraphics::lines.clear();
  founderDisplay::loop();
  waitForText();
  assert(testGraphics::lines.find("Last 4s") != std::string::npos);
  assert(testGraphics::lines.find("Air VPD") != std::string::npos);
  assert(testGraphics::lines.find("1.25 kPa") != std::string::npos);
  assert(founderDisplay::configure(1, 96));
  now += 500;
  testGraphics::lines.clear();
  finishReconfiguration();
  assert(testGraphics::lines.find("Air VPD") != std::string::npos);
  assert(testGraphics::lines.find("1.25 kPa") != std::string::npos);
  check(1, false, "*Estimate");
  assert(testGraphics::lines.find("9.3 C") != std::string::npos);
  assert(testGraphics::lines.find("8.6 g/m3") != std::string::npos);
  assert(testGraphics::lines.find("13.7 C") != std::string::npos);
  assert(founderDisplay::configure(2, 96));
  now += 500;
  preview.absoluteHumidityGm3 = 130.2f;
  check(0, false, "Calculated climate");
  assert(testGraphics::lines.find("13.7 C est") != std::string::npos);
  assert(testGraphics::lines.find("130.2 g/m3") != std::string::npos);
  savedClimatePages = 1;
  check(1, false, "Greenhouse");
  assert(testGraphics::lines.find("1.34 kPa") != std::string::npos);
  assert(testGraphics::lines.find("-- g/m3") != std::string::npos);
  check(1, false, "Greenhouse");
  assert(testGraphics::lines.find("Leaf VPD*") != std::string::npos);
  assert(testGraphics::lines.find("0.85 kPa") != std::string::npos);
  assert(testGraphics::lines.find("-1.5 K") != std::string::npos);
  assert(founderDisplay::configure(1, 96));
  now += 500;
  check(0, false, "*Estimate");
  assert(testGraphics::lines.find("Dew margin") != std::string::npos);
  assert(testGraphics::lines.find("0.85 kPa") != std::string::npos);
  assert(testGraphics::lines.find("-1.5 K") != std::string::npos);
  assert(founderDisplay::configure(2, 96));
  assert(testGraphics::lines.find("2.51 kPa") != std::string::npos);
  assert(testGraphics::lines.find("1.17 kPa") != std::string::npos);
  namedDetailsAvailable = false;
  now += 500;
  check(0, false, "Greenhouse");
  assert(testGraphics::lines.find("-- kPa") != std::string::npos);
  assert(testGraphics::lines.find("-- K") != std::string::npos);
  assert(testGraphics::lines.find("-1.5 K") == std::string::npos);
  savedClimatePages = 0;
  now += 500;
  check(0, false, "Pressure");
  check(0, true, "Climate");
  check(0, true, "SHT4x / Port 3");
  preview = {};
  signalRegistry_invalidate(SIGNAL_CLIMATE_TEMPERATURE_C);
  now += 500;
  testGraphics::lines.clear();
  founderDisplay::loop();
  waitForText();
  assert(testGraphics::lines.find("Offline ") != std::string::npos);
  founderDisplay::navigate(0, false, true);
  check(0, false, "Sensor offline");
  signalRegistry_publish(SIGNAL_CLIMATE_TEMPERATURE_C, 24, "SHT4x@ch3/0x44");
  now += 500;
  check(0, false, "Schedule paused");

  now += 60000;
  founderDisplay::loop();
  assert(!Wire.oledPowered);
  const auto sleepingBytes = Wire.oledBytes;
  now += 3000;
  founderDisplay::loop();
  assert(Wire.oledBytes == sleepingBytes);
  check(0, true, "Press: Menu");  // First input wakes without opening the menu.
  for (unsigned step = 0; step < 7 && !Wire.oledPowered; ++step) founderDisplay::loop();
  assert(Wire.oledPowered);
  check(0, true, "Climate");
  check(3, true, "Settings");
  check(1, true, "Idle after 1 min");
  check(1, true, "GROVA Saver");
  founderDisplay::begin();
  founderDisplay::loop(true);
  now += 60000;
  const auto beforeSaver = Wire.oledBytes;
  founderDisplay::loop();
  assert(Wire.oledPowered && Wire.oledBytes > beforeSaver);
  testGraphics::lines.clear();
  now += 500;
  founderDisplay::loop();
  assert(testGraphics::lines.empty());  // Wordmark is drawn as graphics.
  check(0, true, "Press: Menu");
  check(0, true, "Climate");
  check(3, true, "Settings");
  check(1, true, "Idle after 1 min");
  check(1, true, "Always On");
  now += 60000;
  check(0, false, "Always On");
  assert(Wire.oledPowered);
  check(1, true, "Carousel");
  now += 60000;
  check(0, false, "PAUSED");
  now += 5000;
  check(0, false, "Climate");
  now += 5000;
  check(0, false, "Outputs");
  founderApp::faults = 1;
  now += 250;
  check(0, false, "Warning");
  assert(testGraphics::lines.find("Outputs") == std::string::npos);
  founderApp::faults = 0;
  now += 5000;
  check(0, false, "Fans");
  check(1, false, "Idle after 1 min");  // Wake returns without moving the selection.
  founderDisplay::begin();
  founderDisplay::loop(true);
  now += 65000;
  check(0, false, "Climate");  // Carousel survives reboot.
  check(0, true, "Press: Menu");
  check(0, true, "Climate");
  check(3, true, "Settings");
  check(1, true, "Idle after 1 min");
  check(-1, true, "Always On");
  founderDisplay::navigate(0, false, true);
  check(0, true, "Climate");
  check(4, true, "Service");
  check(1, true, "Output Test");
  check(1, true, "Press Back");
  portAssigned = true;
  check(1, false, "Assigned");
  check(0, true, "Output Test");
  assert(!founderOutputTest::running());
  portAssigned = false;
  paused = false;
  check(0, true, "Pause via Operation");
  assert(!founderOutputTest::running());
  paused = true;
  check(1, false, "Press Run");
  check(0, true, "Press Stop");
  assert(simulatedPort == 0 && simulatedPercent == 100);
  assert(!founderOutputTest::start(1, 100));
  check(0, true, "Press Back");
  assert(simulatedPort == 7);
  check(0, true, "Output Test");
  check(-2, true, "Fan 2");
  check(1, false, "Press Run");
  check(0, true, "Press Stop");
  assert(simulatedPort == 6 && simulatedPercent == 10);
  now += 2000;
  check(1, false, "Press Stop");
  assert(simulatedPercent == 20);
  assert(founderOutputTest::remainingMs() == 8000);
  now += 8000;
  check(0, false, "Press Back");
  assert(simulatedPort == 7);
  check(1, false, "Press Run");
  check(0, true, "Press Stop");
  wifiTesting = true;
  now += 500;
  check(0, false, "Test unavailable");
  assert(simulatedPort == 7);
  wifiTesting = false;
  founderDisplay::navigate(0, false, true);
  check(0, true, "Operation");
  check(1, true, "Resume");
  check(1, true, "Schedule Grow Light");
  assert(paused);
  ++founderEquipment::configRevision;
  check(3, true, "Operation");
  assert(paused);  // Confirm cannot release a different configuration.
  check(1, true, "Resume");
  check(3, false, "Confirm");
  check(0, true, "ACTIVE");
  assert(!paused);
  shownCalendar.epoch = 1800000000;
  shownCalendar.minute = 719;
  founderDisplay::navigate(0, false, true);
  check(0, false, "12:00 Off Grow Light");
  check(0, true, "Devices");
  check(2, true, "Grow Light");
  check(1, true, "OFF");
  check(1, false, "15 min");
  check(0, true, "Override 15:00 left");
  assert(founderEquipment::lightLevel == 100);
  check(0, true, "Schedule");
  assert(founderEquipment::overrideSeconds == 0);
  founderDisplay::navigate(0, false, true);
  check(0, true, "Operation");
  check(1, true, "Pause all");
  check(1, true, "All outputs off");
  assert(!paused);
  check(2, false, "Confirm");
  check(0, true, "PAUSED");
  assert(paused);
  founderDisplay::navigate(0, false, true);
  check(0, true, "Settings");
  check(3, true, "Brightness");
  check(2, true, "Medium");
  check(-2, true, "Low");
  assert(Wire.oledContrast == 0x13);  // First brightness preset in SH1107.
  founderDisplay::begin();
  founderDisplay::loop(true);
  assert(Wire.oledContrast == 0x13);  // Saved preset survives restart.
  // Exercise the local settings menu, then restart in the selected idle page.
  now += 10000;
  check(0, true, "Climate");
  check(3, true, "Settings");
  check(4, true, "Idle Pages");
  testNvs::failKey = "founder-oled/pages-v2";
  check(1, true, "Save error");
  assert(testNvs::data.count("founder-oled/pages-v2") == 0);
  testNvs::failKey = "";
  check(0, true, "- Home");
  check(1, true, "- Climate");
  check(1, true, "- Outputs");
  check(1, true, "Keep 1 page");
  check(1, true, "+ Air values");
  check(-1, true, "- Fans");
  assert(testNvs::data.at("founder-oled/pages-v2")[0] == 16);
  // Legacy idle mode remains readable until the first explicit change.
  const auto idleRecord = testNvs::data.at("founder-oled/idle-v2");
  testNvs::data.erase("founder-oled/idle-v2");
  testNvs::data["founder-oled/idle"] = {3};
  founderDisplay::begin();
  founderDisplay::loop(true);
  now += 60000;
  check(0, false, "Calculated");
  preview = {};
  now += 10000;
  check(0, false, "Air VPD");
  assert(testGraphics::lines.find("-- kPa") != std::string::npos);
  // A different valid mask with the original check byte must use the default.
  testNvs::data["founder-oled/pages"] = {16};
  testNvs::data.at("founder-oled/pages-v2")[0] = 1;
  founderDisplay::begin();
  founderDisplay::loop(true);
  now += 65000;
  check(0, false, "Climate");
  const auto savedWrites = testNvs::writeAttempts;
  testNvs::data["founder-oled/idle-v2"] = idleRecord;
  testNvs::data.at("founder-oled/idle-v2")[0] = 3;  // Always On changed to Carousel.
  Wire.oledContrast = 0;
  testNvs::data.at("founder-oled/brightness-v2")[0] = 1;  // Low changed to Medium.
  founderDisplay::begin();
  founderDisplay::loop(true);
  assert(Wire.oledContrast == 0);  // No separate contrast override after panel initialization.
  now += 65000;
  founderDisplay::loop();
  assert(!Wire.oledPowered);

  auto& saved = testNvs::data.at("founder-oled/panel-v2");
  const auto original = saved;
  assert(original.size() == 4);
  testNvs::data["founder-oled/panel"] = {42, 1};
  testNvs::missKeyOnce = "founder-oled/panel-v2";
  founderDisplay::begin();
  assert(founderDisplay::rotation() == 0 && founderDisplay::offset() == 80);
  assert(saved == original && testNvs::writeAttempts == savedWrites);
  founderDisplay::begin();
  assert(founderDisplay::rotation() == (original[1] & 3) && founderDisplay::offset() == original[0]);
  for (size_t i = 0; i < original.size(); ++i) {
    saved = original;
    saved[i] ^= 1;
    founderDisplay::begin();
    assert(founderDisplay::rotation() == 0 && founderDisplay::offset() == 80);
  }
  saved = {42, 1};
  founderDisplay::begin();
  assert(founderDisplay::offset() == 80);
  saved = original;
  testNvs::failReadKey = "founder-oled/panel-v2";
  founderDisplay::begin();
  assert(founderDisplay::offset() == 80);
  testNvs::failReadKey.clear();
  testNvs::data.erase("founder-oled/panel-v2");
  founderDisplay::begin();
  assert(founderDisplay::rotation() == 1 && founderDisplay::offset() == 42);
  assert(testNvs::writeAttempts == savedWrites);
  testNvs::failReadKey = "founder-oled/panel-v2";
  assert(!founderDisplay::configure(2, 80));
  assert(founderDisplay::rotation() == 1 && founderDisplay::offset() == 42);
  testNvs::failReadKey.clear();
  assert(founderDisplay::configure(2, 80));
  founderDisplay::begin();
  assert(founderDisplay::rotation() == 2 && founderDisplay::offset() == 80);
  // Switching language is an OLED preference. It cannot confirm a release.
  assert(paused && !strcmp(founderDisplay::language(), "en"));
  founderDisplay::loop(true);
  check(0, true, "Press: Menu");
  check(0, true, "Climate");
  check(3, true, "Settings");
  check(5, true, "Language");
  const auto beforeLanguage = testNvs::writeAttempts;
  check(1, false, "Deutsch");
  assert(beforeLanguage == testNvs::writeAttempts);
  testNvs::failKey = "founder-oled/language";
  check(0, true, "Save error");
  assert(!strcmp(founderDisplay::language(), "en"));
  testNvs::failKey.clear();
  check(0, true, "Sprache");
  assert(!strcmp(founderDisplay::language(), "de"));
  founderDisplay::begin();
  founderDisplay::loop(true);
  check(0, true, "PAUSE");
  check(0, true, "Klima");
  preview.vpdKpa = 1.25f;
  check(0, true, "1,25 kPa");
  check(0, true, "Betrieb");
  check(1, true, "Fortsetzen");
  check(1, true, "Freigabe");
  assert(testGraphics::lines.find("Zeitplan Grow Light") != std::string::npos);
  check(0, true, "Betrieb");
  assert(paused);
  founderDisplay::navigate(0, false, true);
  assert(founderDisplay::configure(1, 80));
  now += 500;
  finishReconfiguration();
  check(0, true, "Betrieb");
  check(3, true, "Optionen");
  check(5, true, "Sprache");
  check(-1, true, "Language");
  assert(!strcmp(founderDisplay::language(), "en") && paused);
  auto& locale = testNvs::data.at("founder-oled/language");
  const auto beforeFallback = testNvs::writeAttempts;
  for (const auto& malformed : {std::vector<uint8_t>{1}, std::vector<uint8_t>{1, 255},
                                 std::vector<uint8_t>{2, 253}}) {
    locale = malformed;
    founderDisplay::begin();
    assert(!strcmp(founderDisplay::language(), "en") && testNvs::writeAttempts == beforeFallback);
  }
  testNvs::data.clear();
  warningWake();
  confirmations();
  saverBounds();
  std::cout << "OLED daily operation, stored carousel pages, warning wake, confirmations and diagnostics passed\n";
}
