#include "controller/display.h"
#include "controller/panel_labels.h"

#include <Preferences.h>
#include <Wire.h>
#include <cstdio>
#include <cstring>
#include <esp_timer.h>

#include "boards/grova_core_s3.h"
#include "drivers/ssd1317.h"
#include "controller/app.h"
#include "controller/boot_animation.h"
#include "controller/clock.h"
#include "controller/equipment.h"
#include "controller/i2c_bus.h"
#include "controller/output_test.h"
#include "controller/outputs.h"
#include "controller/storage_readback.h"
#include "controller/virtual_sensors.h"
#include "modules/fan.h"
#include "modules/rest_mode.h"
#include "modules/signal_registry.h"
#include "modules/time_sync.h"
#include "modules/wifi_ota.h"
namespace founderDisplay {
static GrovaSSD1317 oled;
static Preferences displaySettings;
static bool storageReady = false;
static bool german = false;
const char* language() { return german ? "de" : "en"; }

static const char* word(const panel::Caption& caption) {
  return caption.get(german, oled.width() < 128);
}
static const char* word(const char* text) { return text; }

// Keep the checked record separate so a short read cannot look like a legacy value.
template <typename T>
static bool loadSetting(const char* key, const char* legacyKey, T& value) {
  if (!storageReady) return false;
  const auto presence = founderStorage::probeKey(displaySettings, key);
  if (presence == founderStorage::KeyState::Inconsistent) return false;
  if (presence == founderStorage::KeyState::Missing) {
    return legacyKey && displaySettings.getBytesLength(legacyKey) == sizeof(T) &&
           displaySettings.getBytes(legacyKey, &value, sizeof(T)) == sizeof(T);
  }
  T record[2] = {};
  if (displaySettings.getBytesLength(key) != sizeof(record) ||
      displaySettings.getBytes(key, record, sizeof(record)) != sizeof(record) ||
      record[1] != static_cast<T>(~record[0])) return false;
  value = record[0];
  return true;
}

template <typename T>
static bool saveSetting(const char* key, T value) {
  const T record[] = {value, static_cast<T>(~value)};
  bool valid = false;
  return storageReady && founderStorage::saveFixed(displaySettings, key, record, valid);
}

static unsigned rotate = 0, rowOffset = 80;
unsigned rotation() {
  return rotate;
}
unsigned offset() {
  return rowOffset;
}
struct Panel {
  const char* name;
  const char* apiName;
  GrovaOledProfile profile;
  unsigned defaultOffset;
};
static constexpr Panel panels[] = {
    {"SSD1317", "ssd1317", GrovaOledProfile::Ssd1317, 80},
    {"SSD1306", "ssd1306", GrovaOledProfile::Ssd1306, 0},
    {"SSD1312", "ssd1312", GrovaOledProfile::Ssd1312, 0},
    {"SH1107", "sh1107", GrovaOledProfile::Sh1107, 96},
};
static const Panel* panel = &panels[0];

const char* controller() {
  return panel->name;
}

static const Panel* findPanel(const char* name) {
  for (const Panel& candidate : panels) {
    if (!strcmp(candidate.apiName, name)) {
      return &candidate;
    }
  }
  return nullptr;
}
static bool ready = false;
static bool preparing = false, powerOnPending = false, framePending = false;
static constexpr unsigned PagesPerLoop = 2;
static uint32_t preparedAt = 0;
static uint8_t activeAddress = 0;
static founderBoot::Sequence welcome;
static bool lastFrameWelcome = false;
bool present() {
  return ready;
}
enum class Screen {
  Home, Menu, Detail, Operation, ConfirmOperation, Devices, Device, Settings,
  IdleSettings, CarouselSettings, Brightness, Language, Service, TestPorts, TestLevel
};
enum class Detail { Climate, Outputs, Fans, Network };
static constexpr panel::Caption menuItems[] = {panel::BackHome, panel::Climate, panel::Operation, panel::Devices, panel::Settings, panel::Service};
static constexpr panel::Caption settingsItems[] = {panel::Back, panel::IdleMode, panel::Brightness, panel::Network, panel::IdlePages, panel::Language};
static constexpr int SettingsCount = sizeof(settingsItems) / sizeof(settingsItems[0]);
static constexpr panel::Caption serviceItems[] = {panel::Back, panel::OutputTest, panel::Outputs, panel::Fans};
static constexpr panel::Caption brightnessItems[] = {panel::Back, panel::Low, panel::Medium, panel::High};
enum class IdlePage : uint8_t { Home, Climate, Outputs, Fans, AirValues, Count };
static constexpr unsigned IdlePageCount = static_cast<unsigned>(IdlePage::Count);
static constexpr uint8_t DefaultPageMask = 0x0f;
static uint8_t pageMask = DefaultPageMask;
static bool lastPageRequired = false;
static constexpr int MenuCount = sizeof(menuItems) / sizeof(menuItems[0]);
static constexpr int LeftInset = 2;
static Screen screen = Screen::Home;
static int selection = 0, idleSelection = 0, testSelection = 0, testPercent = 0;
static int subSelection = 0, deviceSelection = 0, confirmSelection = 0;
static uint8_t brightness = 2;
static bool brightnessPending = false;
static Screen detailBack = Screen::Menu;
static Detail detailPage = Detail::Climate;
static int climatePage = 0;
static constexpr int BuiltinClimatePages = 2;
static int climatePageCount() {
  return BuiltinClimatePages + 2 * founderVirtualSensors::namedCount();
}
struct Review {
  uint32_t revision, generation, startedAt;
  bool paused;

  void begin() {
    revision = founderEquipment::localRevision();
    generation = founderApp::operationGeneration();
    startedAt = millis();
    paused = restMode_isEnabled();
  }

  bool current() const {
    return revision == founderEquipment::localRevision() &&
           generation == founderApp::operationGeneration() && paused == restMode_isEnabled();
  }
};
static Review review;
// Only a completed frame can offer the next action. In particular, a repeated
// Save press must not cancel the override before "Press Auto" is visible.
enum class Prompt { None, Confirm, Save, Auto, Run };
static Prompt pendingPrompt = Prompt::None, visiblePrompt = Prompt::None;
static uint32_t reviewedSensors = 0;
static bool draftPending = false, timedStopPending = false, deviceRejected = false;
static bool reviewingOverride = false, testStarted = false;
static founderEquipment::LocalMode reviewedMode;
static unsigned deviceIndex = 0, draftPercent = 0;

using founderEquipment::LocalDevice;
using founderEquipment::LocalMode;
constexpr unsigned DeviceCount = founderEquipment::LocalDeviceCount;
struct DeviceList {
  const char* names[DeviceCount + 1] = {word(panel::Back)};
  unsigned indices[DeviceCount] = {};
  int count = 1;
};
static DeviceList devices(bool automatedOnly = false) {
  DeviceList list;
  for (unsigned index = 0; index < DeviceCount; ++index) {
    LocalDevice device{};
    if (founderEquipment::localDevice(index, device) &&
        (!automatedOnly || device.mode != LocalMode::Manual)) {
      list.indices[list.count - 1] = index;
      list.names[list.count++] = device.name;
    }
  }
  return list;
}
static bool testRejected = false, idleSaveFailed = false, panelOff = false;
enum class IdleMode : uint8_t { Off, Grova, AlwaysOn, Carousel };
static IdleMode idleMode = IdleMode::Off;
static constexpr uint32_t IdleTimeoutMs = 60000;
static uint32_t drawAt = 0, probeAt = 0, lastInputAt = 0;
static uint8_t previousFaults = 0, wakingFaults = 0;
static constexpr unsigned FaultBits = 8;  // One timer per bit in activeFaultMask().
static uint32_t warningAt[FaultBits] = {};
static constexpr panel::Caption idleItems[] = {panel::Back, panel::ScreenOff, panel::Saver, panel::AlwaysOn, panel::Carousel};
static constexpr int IdleItemCount = sizeof(idleItems) / sizeof(idleItems[0]);
static constexpr const char* portLabels[] = {"12V 1", "5V 1", "12V 2", "0-10V 1", "0-10V 2"};
static constexpr const char* testItems[] = {nullptr, portLabels[0], portLabels[1], portLabels[2],
    portLabels[3], portLabels[4], "Fan 1", "Fan 2"};
static_assert(sizeof(testItems) / sizeof(testItems[0]) == founderOutputTest::PortCount + 1,
              "Every output must have a list entry");
static struct {
  char source[40] = {};
  uint32_t sampledAt = 0;
  bool valid = false;
} climate;
static bool apply(unsigned rotation, unsigned offset, const Panel* selected) {
  if (!selected || rotation > 3 || offset > oledMaxOffset(selected->profile) || !storageReady) {
    return false;
  }
  uint16_t packed = static_cast<uint16_t>(selected->profile) | (rotation << 8) | offset;
  if (!saveSetting("panel-v2", packed)) {
    return false;
  }
  welcome.dismiss();
  panel = selected;
  rotate = rotation;
  rowOffset = offset;
  oled.setRotation(rotate);
  preparing = framePending = false;
  powerOnPending = false;
  ready = false;
  lastInputAt = millis();
  probeAt = lastInputAt - 10000;
  return true;
}
bool configure(unsigned rotation, unsigned offset, const char* profile) {
  return apply(rotation, offset, profile ? findPanel(profile) : panel);
}

bool selectController(const char* name) {
  const Panel* selected = findPanel(name);
  return selected && apply(rotate, selected->defaultOffset, selected);
}
void begin() {
  preparing = framePending = false;
  powerOnPending = false;
  ready = false;
  activeAddress = 0;
  founderOutputTest::stop();
  screen = Screen::Home;
  pendingPrompt = visiblePrompt = Prompt::None;
  testStarted = draftPending = timedStopPending = reviewingOverride = false;
  selection = 0;
  climate = {};
  panelOff = false;
  previousFaults = wakingFaults = 0;
  lastInputAt = millis();
  welcome.reset(lastInputAt);
  lastFrameWelcome = false;
  storageReady = displaySettings.begin("founder-oled", false);
  uint8_t locale = 0;
  german = loadSetting("language", nullptr, locale) && locale == 1;
  uint8_t idle = 0;
  idleMode = IdleMode::Off;
  if (loadSetting("idle-v2", "idle", idle) &&
      idle <= static_cast<uint8_t>(IdleMode::Carousel)) {
    idleMode = static_cast<IdleMode>(idle);
  }
  uint8_t savedMask = 0;
  pageMask = DefaultPageMask;
  if (loadSetting("pages-v2", "pages", savedMask) &&
      savedMask > 0 && savedMask < (1U << IdlePageCount)) pageMask = savedMask;
  brightness = 2;
  uint8_t storedBrightness = 2;
  if (loadSetting("brightness-v2", "brightness", storedBrightness) && storedBrightness <= 2) {
    brightness = storedBrightness;
  }
  brightnessPending = false;
  panel = &panels[0];
  rotate = 0;
  rowOffset = panel->defaultOffset;
  uint16_t packed = 0;
  if (loadSetting("panel-v2", "panel", packed) &&
      (packed & 0x3C00) == 0) {
    const auto profile = static_cast<GrovaOledProfile>(packed & 0xC000);
    const unsigned offset = packed & 0xFF;
    for (const Panel& candidate : panels) {
      if (profile == candidate.profile && offset <= oledMaxOffset(profile)) {
        panel = &candidate;
        rotate = (packed >> 8) & 3;
        rowOffset = offset;
        break;
      }
    }
  }
  oled.setRotation(rotate);
  probeAt = millis() - 10000;
  drawAt = millis() - 1000;
}
static bool idleDue(uint32_t now) {
  return idleMode != IdleMode::AlwaysOn && now - lastInputAt >= IdleTimeoutMs;
}

static int cycle(int current, int turn, int count) {
  return (current + turn % count + count) % count;
}

static bool testPortAssigned() {
  return testSelection > 0 && founderOutputs::assigned(testSelection - 1);
}

// Run both before consuming input and while the display is idle. A temporary
// interlock must invalidate a draft even if it clears before the next press.
static bool discardStaleReview(uint32_t now) {
  const bool expired = !ready || wifiOTA_provisioningActive() || now - review.startedAt >= IdleTimeoutMs;
  if (screen == Screen::ConfirmOperation) {
    if (!expired && review.current() && !founderOutputTest::running() &&
        (!review.paused || (founderApp::canResume() &&
                            reviewedSensors == founderVirtualSensors::localRevision()))) return false;
    screen = Screen::Operation;
    subSelection = 0;
  } else if (screen == Screen::Device && (draftPending || timedStopPending || reviewingOverride)) {
    LocalDevice device{};
    if (!expired && review.current() && founderEquipment::localDevice(deviceIndex, device) &&
        device.mode == reviewedMode && reviewingOverride == (device.overrideSeconds != 0) &&
        (timedStopPending ? device.percent != 0 : founderEquipment::canSetLocalLevel(deviceIndex, device)))
      return false;
    draftPending = timedStopPending = reviewingOverride = false;
    deviceSelection = 0;
    screen = Screen::Devices;
  } else if (screen == Screen::TestLevel && !founderOutputTest::running() && (testPercent || testStarted)) {
    if (!testStarted && !expired && review.current() && founderOutputTest::available() && !testPortAssigned())
      return false;
    testStarted = false;
    testPercent = 0;
  } else {
    return false;
  }
  return true;
}

static void navigateTest(int turn, bool pressed, Prompt offered) {
  const int step = testSelection <= 3 ? 100 : 10;
  const int target = constrain(testPercent + constrain(turn, -1, 1) * step, 0, 100);
  if (founderOutputTest::running()) {
    if (pressed || (turn && target == 0)) {
      founderOutputTest::stop();
      testStarted = false;
      testPercent = 0;
    } else if (turn && target != testPercent && review.current() && founderOutputTest::setLevel(target)) {
      testPercent = target;
    }
    return;
  }
  if (pressed && !turn && testPercent == 0) {
    screen = Screen::TestPorts;
    return;
  }
  if (!founderOutputTest::available() || testPortAssigned()) return;
  if (turn) {
    if (!testPercent) review.begin();
    testRejected = false;
    testPercent = target;
    return;
  }
  if (pressed && offered == Prompt::Run) {
    testStarted = founderOutputTest::start(testSelection - 1, testPercent);
    testRejected = !testStarted;
    if (testRejected) testPercent = 0;
  }
}

static void showDetail(Detail page, Screen back) {
  detailPage = page;
  climatePage = 0;
  detailBack = back;
  screen = Screen::Detail;
}

static void confirmOperation(int turn, bool pressed, Prompt offered) {
  const int confirm = review.paused ? devices(true).count + 1 : 2;
  confirmSelection = constrain(confirmSelection + turn, 0, confirm);
  if (!pressed || turn) return;
  if (confirmSelection == confirm && offered == Prompt::Confirm) {
    deviceRejected = !founderApp::setRest(!review.paused);
    screen = Screen::Operation;
    subSelection = 0;
  } else if (confirmSelection == 0) {
    screen = Screen::Operation;
  }
}

static void navigateDevice(int turn, bool pressed, Prompt offered) {
  LocalDevice device{};
  if (!review.current() || !founderEquipment::localDevice(deviceIndex, device) ||
      device.mode != reviewedMode) {
    deviceSelection = 0;
    screen = Screen::Devices;
    return;
  }
  if (device.timed) {
    if (turn) {
      timedStopPending = turn > 0 && device.percent != 0;
      review.startedAt = millis();
      deviceRejected = false;
      return;
    }
    if (pressed && timedStopPending && device.percent) {
      deviceRejected = !(device.mode == LocalMode::Manual
          ? founderEquipment::stopLocalTimed(deviceIndex) : founderApp::setRest(true));
      timedStopPending = false;
    } else if (pressed) {
      screen = Screen::Devices;
    }
    return;
  }
  if (turn) {
    if (!founderEquipment::canSetLocalLevel(deviceIndex, device)) {
      deviceRejected = true;
      return;
    }
    if (!draftPending) review.startedAt = millis();
    const int current = draftPending ? draftPercent : device.percent;
    const int step = device.variable ? 10 : 100;
    const int target = constrain(current + constrain(turn, -1, 1) * step, 0, 100);
    draftPercent = target;
    draftPending = draftPercent != device.percent;
    deviceRejected = false;
    return;
  }
  if (pressed && draftPending) {
    if (offered != Prompt::Save) return;
    deviceRejected = !founderEquipment::setLocalLevel(deviceIndex, draftPercent);
    draftPending = false;
    if (!deviceRejected && device.mode != LocalMode::Manual) {
      reviewingOverride = true;
      review.startedAt = millis();
    }
  } else if (pressed && reviewingOverride && device.overrideSeconds && !review.paused) {
    if (offered != Prompt::Auto) return;
    founderEquipment::cancelLocalOverride(deviceIndex);
    reviewingOverride = false;
  } else if (pressed) {
    screen = Screen::Devices;
  }
}

void navigate(int turn, bool pressed, bool held) {
  if (!turn && !pressed && !held) return;
  const uint32_t now = millis();
  const bool discarded = discardStaleReview(now);
  if (!ready || wifiOTA_provisioningActive()) return;
  const bool waking = idleDue(now) || panelOff;
  const Prompt offered = visiblePrompt;
  pendingPrompt = visiblePrompt = Prompt::None;
  lastInputAt = now;
  drawAt = now - 500;
  if (waking || welcome.active(now)) {
    welcome.dismiss();
    return;
  }
  if (held) {
    founderOutputTest::stop();
    screen = Screen::Home;
    return;
  }
  if (discarded) return;
  switch (screen) {
    case Screen::Home:
      screen = Screen::Menu;
      selection = 1;
      break;
    case Screen::Menu:
      selection = cycle(selection, turn, MenuCount);
      if (pressed) {
        subSelection = 0;
        deviceRejected = false;
        switch (selection) {
          case 0: screen = Screen::Home; break;
          case 1: showDetail(Detail::Climate, Screen::Menu); break;
          case 2: screen = Screen::Operation; break;
          case 3: deviceSelection = 0; screen = Screen::Devices; break;
          case 4: screen = Screen::Settings; break;
          case 5: screen = Screen::Service; break;
        }
      }
      break;
    case Screen::Detail:
      if (pressed) {
        screen = detailBack;
      } else if (detailPage == Detail::Climate && turn) {
        const int count = climatePageCount();
        climatePage = cycle(climatePage < count ? climatePage : 0, turn, count);
      }
      break;
    case Screen::Operation:
      if (turn) deviceRejected = false;
      subSelection = cycle(subSelection, turn, 2);
      if (pressed && subSelection) {
        review.begin();
        reviewedSensors = founderVirtualSensors::localRevision();
        confirmSelection = 0;
        screen = Screen::ConfirmOperation;
      } else if (pressed) {
        screen = Screen::Menu;
      }
      break;
    case Screen::ConfirmOperation:
      confirmOperation(turn, pressed, offered);
      break;
    case Screen::Devices: {
      const auto list = devices();
      deviceSelection = cycle(deviceSelection, turn, list.count);
      if (pressed && deviceSelection) {
        deviceIndex = list.indices[deviceSelection - 1];
        LocalDevice device{};
        if (!founderEquipment::localDevice(deviceIndex, device)) break;
        review.begin();
        reviewedMode = device.mode;
        reviewingOverride = device.overrideSeconds != 0;
        draftPending = timedStopPending = deviceRejected = false;
        screen = Screen::Device;
      } else if (pressed) {
        screen = Screen::Menu;
      }
      break;
    }
    case Screen::Device:
      navigateDevice(turn, pressed, offered);
      break;
    case Screen::Settings:
      subSelection = cycle(subSelection, turn, SettingsCount);
      if (pressed) {
        switch (subSelection) {
          case 0: screen = Screen::Menu; break;
          case 1:
            idleSelection = static_cast<int>(idleMode) + 1;
            idleSaveFailed = false;
            screen = Screen::IdleSettings;
            break;
          case 2:
            idleSelection = brightness + 1;
            idleSaveFailed = false;
            screen = Screen::Brightness;
            break;
          case 3: showDetail(Detail::Network, Screen::Settings); break;
          case 4:
            idleSelection = 0;
            idleSaveFailed = lastPageRequired = false;
            screen = Screen::CarouselSettings;
            break;
          case 5:
            idleSelection = german ? 2 : 1;
            idleSaveFailed = false;
            screen = Screen::Language;
            break;
        }
      }
      break;
    case Screen::CarouselSettings:
      idleSelection = cycle(idleSelection, turn, IdlePageCount + 1);
      if (turn) idleSaveFailed = lastPageRequired = false;
      if (pressed && idleSelection == 0) screen = Screen::Settings;
      else if (pressed) {
        const uint8_t next = pageMask ^ (1U << (idleSelection - 1));
        lastPageRequired = next == 0;
        if (!lastPageRequired) {
          idleSaveFailed = !saveSetting("pages-v2", next);
          if (!idleSaveFailed) pageMask = next;
        }
      }
      break;
    case Screen::Language:
      idleSelection = cycle(idleSelection, turn, 3);
      if (pressed && idleSelection == 0) {
        screen = Screen::Settings;
      } else if (pressed) {
        const uint8_t choice = idleSelection - 1;
        idleSaveFailed = !saveSetting("language", choice);
        if (!idleSaveFailed) german = choice == 1;
      }
      break;
    case Screen::Brightness:
      idleSelection = cycle(idleSelection, turn, 4);
      if (pressed && idleSelection == 0) {
        screen = Screen::Settings;
      } else if (pressed) {
        const uint8_t choice = idleSelection - 1;
        if (choice != brightness) {
          idleSaveFailed = !saveSetting("brightness-v2", choice);
          if (!idleSaveFailed) {
            brightness = choice;
            brightnessPending = true;
          }
        }
      }
      break;
    case Screen::Service:
      subSelection = cycle(subSelection, turn, 4);
      if (pressed) {
        switch (subSelection) {
          case 0: screen = Screen::Menu; break;
          case 1: testSelection = 0; screen = Screen::TestPorts; break;
          case 2: showDetail(Detail::Outputs, Screen::Service); break;
          case 3: showDetail(Detail::Fans, Screen::Service); break;
        }
      }
      break;
    case Screen::IdleSettings:
      idleSelection = cycle(idleSelection, turn, IdleItemCount);
      if (pressed) {
        if (idleSelection == 0) {
          screen = Screen::Settings;
          break;
        }
        const uint8_t choice = idleSelection - 1;
        if (choice != static_cast<uint8_t>(idleMode)) {
          idleSaveFailed = !saveSetting("idle-v2", choice);
          if (!idleSaveFailed) {
            idleMode = static_cast<IdleMode>(choice);
          }
        }
      }
      break;
    case Screen::TestPorts:
      testSelection = cycle(testSelection, turn, founderOutputTest::PortCount + 1);
      if (pressed) {
        testRejected = false;
        testStarted = false;
        testPercent = 0;
        screen = testSelection == 0 ? Screen::Service : Screen::TestLevel;
      }
      break;
    case Screen::TestLevel:
      navigateTest(turn, pressed, offered);
      break;
  }
}

static void text(int x, int y, const char* label, int size = 1, bool inverted = false) {
  // The fixed GFX font uses a 6x8 cell. Bound each label to its own row.
  x += LeftInset;
  char line[22];
  snprintf(line, sizeof(line), "%.*s", (oled.width() - x) / (6 * size), label);
  oled.setTextSize(size);
  oled.setTextColor(inverted ? 0 : 1);
  oled.setCursor(x, y);
  oled.print(static_cast<const char*>(line));
}

static void number(int x, int y, char* value, int size = 1) {
  if (german) {
    if (auto* dot = strchr(value, '.')) *dot = ',';
  }
  text(x, y, value, size);
}

static void divider(int y) {
  founderBoot::rect(oled, LeftInset, y, oled.width() - LeftInset, 1, true);
}

static void footer(const char* label) {
  divider(oled.height() - 11);
  text(0, oled.height() - 8, label);
}

static void reading(char* out, size_t length, SignalId id, const char* unit) {
  const auto value = signalRegistry_read(id);
  if (value.valid) {
    snprintf(out, length, "%.0f%s", value.value, unit);
  } else {
    snprintf(out, length, "--%s", unit);
  }
}

static void updateClimate() {
  const auto reading = signalRegistry_read(SIGNAL_CLIMATE_TEMPERATURE_C);
  climate.valid = reading.valid;
  if (reading.valid) {
    climate.sampledAt = reading.updatedAtMs;
    snprintf(climate.source, sizeof(climate.source), "%s", reading.source);
  }
}

static void climateInfo(bool wide) {
  if (!climate.source[0]) {
    text(0, 16, word(panel::Waiting));
    text(wide ? 48 : 0, wide ? 16 : 26, word(panel::ForSensor));
    return;
  }
  char source[22];
  char status[22];
  const char* port = strchr(climate.source, '@');
  const int length = port ? port - climate.source : strlen(climate.source);
  snprintf(source, sizeof(source), "%.*s", length, climate.source);
  if (port && !strncmp(port, "@ch", 3) && port[3] >= '0' && port[3] <= '7') {
    if (wide) {
      snprintf(source, sizeof(source), "%.*s / Port %c", length, climate.source, port[3]);
    } else {
      snprintf(status, sizeof(status), "Port %c", port[3]);
      text(0, 26, status);
    }
  }
  text(0, wide ? 14 : 16, source);
  const auto seconds = uint32_t(millis() - climate.sampledAt) / 1000;
  const char* label = !climate.valid ? word(panel::Offline) : seconds >= 4 ? word(panel::Last) : word(panel::Age);
  snprintf(status, sizeof(status), "%s %lus", label, static_cast<unsigned long>(seconds));
  text(wide ? 48 : 0, wide ? 5 : 36, status);
}

static void home(bool carousel = false) {
  const bool wide = oled.width() >= 128;
  const bool paused = restMode_isEnabled();
  for (unsigned i = 0; i < 5; ++i) {
    founderBoot::letter(oled, i, LeftInset + i * 6, 5, 1);
  }
  const int badgeX = wide ? 85 : 0;
  const int badgeY = wide ? 3 : 18;
  founderBoot::rect(oled, badgeX + LeftInset, badgeY, 40, 11, paused);
  text(badgeX + 3, badgeY + 2, paused ? word(panel::Paused) : word(panel::Active), 1, paused);
  divider(wide ? 16 : 34);

  char value[22];
  const auto calendar = founderClock::calendar();
  if (calendar.epoch) {
    snprintf(value, sizeof(value), "%02u:%02u", calendar.minute / 60, calendar.minute % 60);
  } else {
    snprintf(value, sizeof(value), "--:--");
  }
  text(0, wide ? 25 : 43, value, 2);
  const int climateX = wide ? 75 : 0;
  const int climateY = wide ? 21 : 72;
  reading(value, sizeof(value), SIGNAL_CLIMATE_TEMPERATURE_C, " C");
  text(climateX, climateY, value);
  reading(value, sizeof(value), SIGNAL_CLIMATE_HUMIDITY_PCT, " %");
  text(climateX, climateY + 10, value);
  if (!climate.valid && climate.source[0]) {
    text(0, wide ? 44 : 100, word(panel::SensorOffline));
  } else if (paused) {
    text(0, wide ? 44 : 100, word(panel::SchedulePaused));
  } else {
    const auto action = founderEquipment::nextAction(calendar);
    if (action.name) {
      char target[6];
      if (action.pulse || !action.percent || !action.variable) {
        snprintf(target, sizeof(target), "%s", action.pulse ? word(panel::Run) : action.percent ? word(panel::On) : word(panel::Off));
      } else {
        snprintf(target, sizeof(target), "%u%%", action.percent);
      }
      if (wide) {
        snprintf(value, sizeof(value), "%02u:%02u %s %.*s", action.minute / 60, action.minute % 60,
                 target, 14 - int(strlen(target)), action.name);
      } else {
        snprintf(value, sizeof(value), "%02u:%02u %s", action.minute / 60, action.minute % 60, target);
      }
      text(0, wide ? 44 : 100, value);
    } else {
      text(0, wide ? 44 : 100, wifiOTA_isConnected() ? word(panel::WifiOn) :
           wifiOTA_directMode() && wifiOTA_setupActive() ? word(panel::Direct) : word(panel::NoWifi));
    }
  }
  footer(carousel ? word(panel::TurnPress) : word(panel::PressMenu));
}

template<class Entry>
static void list(const char* title, const Entry* entries, int count, int selected,
                 int saved = -1) {
  text(0, 5, title);
  divider(13);
  const int rows = (oled.height() - 23) / 8;
  const int maximumStart = count > rows ? count - rows : 0;
  const int start = constrain(selected - rows / 2, 0, maximumStart);
  for (int i = start; i < count && i < start + rows; ++i) {
    const int y = 14 + (i - start) * 8;
    if (i == selected) {
      founderBoot::rect(oled, LeftInset, y, oled.width() - LeftInset, 7, true);
    }
    text(0, y, word(entries[i]), 1, i == selected);
    if (i == saved) {
      text(oled.width() - 8, y, "*", 1, i == selected);
    }
  }
}

static void menu() {
  list(word(panel::Menu), menuItems, MenuCount, selection);
  footer(word(panel::MenuHelp));
}

static const char* modeLabel(LocalMode mode) {
  switch (mode) {
    case LocalMode::Manual: return word(panel::Manual);
    case LocalMode::Scheduled: return word(panel::Schedule);
    case LocalMode::Sensor: return word(panel::Sensor);
  }
  return "";
}

static void operation() {
  const bool paused = restMode_isEnabled();
  const char* actions[] = {word(panel::Back), paused ? word(panel::Resume) : word(panel::PauseAll)};
  list(word(panel::Operation), actions, 2, subSelection);
  text(0, 37, paused ? word(panel::Paused) : word(panel::Active));
  footer(deviceRejected ? word(panel::BlockedAction) : word(panel::TurnPress));
}

static void operationReview() {
  pendingPrompt = Prompt::Confirm;
  if (!review.paused) {
    const char* entries[] = {word(panel::Cancel), word(panel::AllOff), word(panel::Confirm)};
    list(word(panel::PauseAll), entries, 3, confirmSelection);
  } else {
    const auto automated = devices(true);
    const bool wide = oled.width() >= 128;
    const char* entries[DeviceCount + 3] = {word(panel::Cancel), word(panel::Enable)};
    char rows[DeviceCount][22] = {};
    for (int i = 1; i < automated.count; ++i) {
      LocalDevice device{};
      founderEquipment::localDevice(automated.indices[i - 1], device);
      if (wide) {
        snprintf(rows[i - 1], sizeof(rows[i - 1]), "%s %.11s", modeLabel(device.mode), device.name);
      } else {
        snprintf(rows[i - 1], sizeof(rows[i - 1]), "%c %.8s",
                 device.mode == LocalMode::Scheduled ? 'T' : 'S', device.name);
      }
      entries[i + 1] = rows[i - 1];
    }
    entries[automated.count + 1] = word(panel::Confirm);
    list(word(panel::Resume), entries, automated.count + 2, confirmSelection);
  }
  footer(word(panel::Review));
}

static void deviceList() {
  const auto listData = devices();
  list(word(panel::Devices), listData.names, listData.count, constrain(deviceSelection, 0, listData.count - 1));
  if (listData.count == 1) text(0, 29, word(panel::NoDevices));
  footer(word(panel::TurnPress));
}

static void deviceScreen() {
  LocalDevice device{};
  if (!founderEquipment::localDevice(deviceIndex, device) ||
      review.revision != founderEquipment::localRevision()) {
    text(0, 12, word(panel::Changed));
    footer(word(panel::PressBack));
    return;
  }
  text(0, 5, device.name);
  divider(13);
  char line[22];
  const bool wide = oled.width() >= 128;
  if (device.timed) {
    text(0, 17, device.percent ? word(panel::Running) : word(panel::Stopped));
    text(0, 29, modeLabel(device.mode));
    if (timedStopPending) {
      text(0, 40, device.mode == LocalMode::Manual ? word(panel::StopDevice) : (word(panel::PauseToStop)));
    } else if (device.percent) {
      text(0, 40, word(panel::TurnStop));
    }
    footer(deviceRejected ? word(panel::StopError) : timedStopPending ? word(panel::PressStop) : word(panel::PressBack));
    return;
  }
  const unsigned level = draftPending ? draftPercent : device.percent;
  if (device.variable) {
    snprintf(line, sizeof(line), "%u%%", level);
  } else {
    snprintf(line, sizeof(line), "%s", level ? word(panel::Enabled) : word(panel::Disabled));
  }
  text(0, 17, line, 2);
  if (device.overrideSeconds) {
    snprintf(line, sizeof(line), german ? (wide ? "Manuell noch %u:%02u" : "Noch %u:%02u") :
             (wide ? "Override %u:%02u left" : "Ov. %u:%02u"),
             device.overrideSeconds / 60, device.overrideSeconds % 60);
    text(0, 37, line);
  } else if (draftPending && device.mode != LocalMode::Manual) {
    text(0, 37, word(panel::Override));
  } else {
    text(0, 37, modeLabel(device.mode));
  }
  footer(deviceRejected ? word(panel::Blocked) : draftPending ? word(panel::PressSave)
      : device.overrideSeconds ? word(panel::PressAuto) : word(panel::SetBack));
  if (!deviceRejected) {
    if (draftPending) pendingPrompt = Prompt::Save;
    else if (device.overrideSeconds) pendingPrompt = Prompt::Auto;
  }
}

static void brightnessScreen() {
  list(word(panel::Brightness), brightnessItems, 4, idleSelection, brightness + 1);
  footer(idleSaveFailed ? word(panel::SaveError) : word(panel::PressSave));
}

static void carouselSettings() {
  const char* names[] = {word(panel::Home), word(panel::Climate), word(panel::Outputs), word(panel::Fans), word(panel::AirValues)};
  static_assert(sizeof(names) / sizeof(names[0]) == IdlePageCount, "Every idle page needs a label");
  char rows[IdlePageCount][16];
  const char* entries[IdlePageCount + 1] = {word(panel::Back)};
  for (unsigned i = 0; i < IdlePageCount; ++i) {
    snprintf(rows[i], sizeof(rows[i]), "%c %s", pageMask & (1U << i) ? '+' : '-', names[i]);
    entries[i + 1] = rows[i];
  }
  list(word(panel::IdlePages), entries, IdlePageCount + 1, idleSelection);
  footer(idleSaveFailed ? word(panel::SaveError) : lastPageRequired ? word(panel::KeepPage) : word(panel::Toggle));
}
static void idleSettings() {
  list(word(panel::IdleTime), idleItems, IdleItemCount, idleSelection,
       static_cast<int>(idleMode) + 1);
  footer(idleSaveFailed ? word(panel::SaveError) : word(panel::SavedStar));
}

static void testPorts() {
  const char* items[founderOutputTest::PortCount + 1] = {word(panel::Back)};
  for (unsigned i = 1; i <= founderOutputTest::PortCount; ++i) items[i] = testItems[i];
  list(word(panel::OutputTest), items, founderOutputTest::PortCount + 1, testSelection);
  footer(word(panel::TurnPress));
}

static void testLevel() {
  text(0, 5, testItems[testSelection]);
  divider(13);
  char value[22];
  if (testSelection <= 3) {
    snprintf(value, sizeof(value), "%s", testPercent ? word(panel::Enabled) : word(panel::Disabled));
  } else if (testSelection <= 5) {
    snprintf(value, sizeof(value), "%.1f V", testPercent / 10.0);
  } else {
    snprintf(value, sizeof(value), "%d%%", testPercent);
  }
  number(0, 17, value, 2);
  if (founderOutputTest::running()) {
    snprintf(value, sizeof(value), german ? "Noch %us" : "%us left", (founderOutputTest::remainingMs() + 999) / 1000);
    text(0, 38, value);
    footer(word(panel::StopHelp));
  } else if (testPortAssigned()) {
    text(0, 36, word(panel::Assigned));
    text(0, 45, word(panel::Unassign));
    footer(word(panel::HoldHome));
  } else if (!founderOutputTest::available()) {
    text(0, 38, restMode_isEnabled() ? (word(panel::Unavailable))
                                    : (word(panel::PauseCore)));
    footer(word(panel::HoldHome));
  } else {
    text(0, 38, testRejected ? word(panel::TestError) : word(panel::SetLevel));
    footer(testPercent ? word(panel::PressRun) : word(panel::PressBack));
    if (testPercent) pendingPrompt = Prompt::Run;
  }
}

static void calculatedClimate(bool wide, int page, bool idle = false) {
  grovaClimate::AirValues values;
  founderVirtualSensors::LeafAndCondensation measurements;
  const int namedPage = page - BuiltinClimatePages;
  const auto namedCount = static_cast<int>(founderVirtualSensors::namedCount());
  const bool extraPage = namedPage >= namedCount && namedCount > 0;
  const char* name = namedPage >= 0
                         ? founderVirtualSensors::readClimatePage(
                               extraPage ? namedPage - namedCount : namedPage, values,
                               extraPage ? &measurements : nullptr)
                         : nullptr;
  if (name && extraPage) {
    text(0, 5, name);
    divider(13);
    text(0, 17, measurements.estimatedLeaf ? word(panel::LeafEstimate) : word(panel::Leaf));
    text(0, wide ? 32 : 52, word(panel::Margin));
    char value[16];
    snprintf(value, sizeof(value), isfinite(measurements.leafVpd) ? "%.2f kPa" : "-- kPa",
             measurements.leafVpd);
    number(wide ? 65 : 0, wide ? 17 : 30, value);
    snprintf(value, sizeof(value), isfinite(measurements.dewPointMargin) ? "%.1f K" : "-- K",
             measurements.dewPointMargin);
    number(wide ? 65 : 0, wide ? 32 : 62, value);
    if (measurements.estimatedLeaf) text(0, wide ? 24 : 41, word(panel::Estimate));
    snprintf(value, sizeof(value), isfinite(values.vaporKpa) ? "%.2f kPa" : "-- kPa",
             values.vaporKpa);
    text(0, wide ? 40 : 73, word(panel::Vapor));
    number(wide ? 65 : 0, wide ? 40 : 83, value);
    snprintf(value, sizeof(value), isfinite(values.saturationKpa) ? "%.2f kPa" : "-- kPa",
             values.saturationKpa);
    text(0, wide ? 48 : 94, word(panel::Saturation));
    number(wide ? 65 : 0, wide ? 48 : 104, value);
    footer(word(panel::PageHelp));
    return;
  }
  if (!name) {
    name = word(panel::Calculated);
    values = founderApp::climatePreviewValues();
  }
  text(0, 5, name);
  divider(13);
  const char* labels[] = {word(panel::AirVpd), word(panel::DewPoint), word(panel::Absolute), word(panel::WetBulb)};
  const char* units[] = {"kPa", "C", "g/m3", "C"};
  const float samples[] = {values.vpdKpa, values.dewPointC, values.absoluteHumidityGm3,
                           values.wetBulbEstimatedC};
  for (unsigned i = 0; i < 4; ++i) {
    char value[16];
    const char* suffix = wide && i == 3 ? word(panel::Estimated) : "";
    if (isfinite(samples[i])) {
      snprintf(value, sizeof(value), i == 0 ? "%.2f %s%s" : "%.1f %s%s", samples[i], units[i], suffix);
    } else {
      snprintf(value, sizeof(value), "-- %s%s", units[i], suffix);
    }
    const int y = 17 + int(i) * (wide ? 9 : 20);
    text(0, y, labels[i]);
    number(wide ? 65 : 0, wide ? y : y + 9, value);
  }
  if (!wide) text(0, 103, word(panel::Estimate));
  footer(idle ? word(panel::TurnPress) : word(panel::PageHelp));
}

static void accessPointDetails(bool commissioning) {
  const char* lines[] = {commissioning ? word(panel::Setup) : "", wifiOTA_setupSSID(),
                         wifiOTA_setupPassword(), wifiOTA_setupIP(),
                         commissioning ? wifiOTA_setupState() : "",
                         commissioning && wifiOTA_isConnected() ? wifiOTA_getIP() : ""};
  const size_t width = (oled.width() - LeftInset) / 6;
  const int bottom = oled.height() - (commissioning ? 0 : 11);
  int y = commissioning ? 5 : 17;
  for (const char* line : lines) {
    for (size_t i = 0, length = strlen(line); i < length; i += width) {
      if (y + 8 > bottom) return;
      text(0, y, line + i);
      y += 8;
    }
  }
}

static void detail(Detail page, bool carousel = false) {
  const bool wide = oled.width() >= 128;
  if (page == Detail::Climate && !carousel) {
    if (climatePage >= climatePageCount()) climatePage = 0;
    if (climatePage > 0) {
      calculatedClimate(wide, climatePage);
      return;
    }
  }
  const char* titles[] = {word(panel::Climate), word(panel::Outputs), word(panel::Fans), word(panel::Network)};
  const bool directNetwork = page == Detail::Network && wifiOTA_directMode() && wifiOTA_setupActive();
  text(0, 5, directNetwork ? word(panel::Direct) : titles[static_cast<unsigned>(page)]);
  divider(13);
  char value[24];
  switch (page) {
    case Detail::Climate: {
      climateInfo(wide);
      const float vpd = founderApp::climatePreviewValues().vpdKpa;
      char vpdText[16];
      if (isfinite(vpd)) {
        snprintf(vpdText, sizeof(vpdText), "%.2f kPa", vpd);
      } else {
        snprintf(vpdText, sizeof(vpdText), "-- kPa");
      }
      if (!wide) {
        reading(value, sizeof(value), SIGNAL_CLIMATE_TEMPERATURE_C, " C");
        text(0, 45, word(panel::Temp)); text(0, 53, value);
        reading(value, sizeof(value), SIGNAL_CLIMATE_HUMIDITY_PCT, " %");
        text(0, 64, word(panel::Humidity)); text(0, 72, value);
        reading(value, sizeof(value), SIGNAL_CLIMATE_PRESSURE_HPA, " hPa");
        text(0, 83, word(panel::Pressure)); text(0, 91, value);
        text(0, 102, word(panel::AirVpd)); number(0, 110, vpdText);
      } else {
        reading(value, sizeof(value), SIGNAL_CLIMATE_TEMPERATURE_C, " C");
        text(0, 22, word(panel::Temperature)); text(72, 22, value);
        reading(value, sizeof(value), SIGNAL_CLIMATE_HUMIDITY_PCT, " %");
        text(0, 30, word(panel::Humidity)); text(72, 30, value);
        reading(value, sizeof(value), SIGNAL_CLIMATE_PRESSURE_HPA, " hPa");
        text(0, 38, word(panel::Pressure)); text(72, 38, value);
        text(0, 46, word(panel::AirVpd)); number(72, 46, vpdText);
      }
      break;
    }
    case Detail::Outputs: {
      text(wide ? 48 : 0, wide ? 5 : 106, word(panel::Setpoints));
      for (unsigned i = 0; i < sizeof(portLabels) / sizeof(portLabels[0]); ++i) {
        const float percent = founderOutputs::applied(i);
        if (founder::OUTPUTS[i].analog) {
          snprintf(value, sizeof(value), "%.1f V", percent / 10);
        } else {
          snprintf(value, sizeof(value), "%s", percent > 0 ? word(panel::On) : word(panel::Off));
        }
        const int y = 15 + i * (wide ? 8 : 18);
        text(0, y, portLabels[i]);
        number(wide ? 65 : 0, wide ? y : y + 8, value);
      }
      break;
    }
    case Detail::Fans:
      if (wide) {
        snprintf(value, sizeof(value), "Fan 1 %d%% / %d RPM", getFanPercent(), getFanRPM());
        text(0, 17, value);
        snprintf(value, sizeof(value), "Fan 2 %d%% / %d RPM", getFan2Percent(), getFan2RPM());
        text(0, 29, value);
      } else {
        snprintf(value, sizeof(value), "Fan 1 %d%%", getFanPercent());
        text(0, 17, value);
        snprintf(value, sizeof(value), "%d RPM", getFanRPM());
        text(0, 26, value);
        snprintf(value, sizeof(value), "Fan 2 %d%%", getFan2Percent());
        text(0, 44, value);
        snprintf(value, sizeof(value), "%d RPM", getFan2RPM());
        text(0, 53, value);
      }
      break;
    case Detail::Network:
      if (directNetwork) {
        accessPointDetails(false);
      } else if (wifiOTA_isConnected()) {
        text(0, 17, word(panel::Connected));
        text(0, 29, word(panel::Browser));
        const char* ip = wifiOTA_getIP();
        if (wide) {
          text(0, 40, ip);
        } else {
          const char* firstDot = strchr(ip, '.');
          const char* secondDot = firstDot ? strchr(firstDot + 1, '.') : nullptr;
          snprintf(value, sizeof(value), "%.*s", secondDot ? int(secondDot - ip + 1) : 15, ip);
          text(0, 41, value);
          if (secondDot) text(0, 50, secondDot + 1);
        }
      } else {
        text(0, 17, word(panel::NoWifi));
      }
      break;
  }
  if (carousel) {
    footer(word(panel::TurnPress));
  } else if (page == Detail::Climate) {
    footer(word(panel::PageHelp));
  } else {
    footer(word(panel::BackHelp));
  }
}

static int bounce(uint32_t travel, int limit) {
  const uint32_t step = travel % (2 * limit);
  return step <= unsigned(limit) ? step : 2 * limit - step;
}

static void saver(uint32_t idleMs) {
  const int scale = oled.width() >= 128 ? 2 : 1;
  const int x = bounce(idleMs / 85, oled.width() - 29 * scale);
  const int y = bounce(idleMs / 112, oled.height() - 7 * scale);
  for (unsigned i = 0; i < 5; ++i) {
    founderBoot::letter(oled, i, x + i * 6 * scale, y, scale);
  }
}

static void warning() {
  text(0, 5, word(panel::Warning));
  divider(13);
  text(0, 20, word(panel::CheckSystem));
  text(0, 32, restMode_isEnabled() ? word(panel::Paused) : word(panel::Active));
  footer(word(panel::TurnPress));
}

// Observe edges even while awake. A warning never counts as encoder activity.
static bool idleWarning(uint32_t now, bool idle) {
  if (idleMode == IdleMode::AlwaysOn) return false;
  if (idleMode == IdleMode::Carousel) return idle && founderApp::hasFault();
  const uint8_t active = founderApp::activeFaultMask();
  const uint8_t raised = active & ~previousFaults;
  previousFaults = active;
  wakingFaults = idle ? (wakingFaults & active) | raised : 0;
  if (!wakingFaults) return false;
  for (unsigned i = 0; i < FaultBits; ++i) {
    const uint8_t bit = 1U << i;
    if (!(wakingFaults & bit)) continue;
    if (raised & bit) warningAt[i] = now;
    else if (now - warningAt[i] >= IdleTimeoutMs) wakingFaults &= ~bit;
  }
  return wakingFaults != 0;
}

static void carousel(uint32_t idleMs) {
  IdlePage selected[IdlePageCount];
  unsigned count = 0;
  for (unsigned page = 0; page < IdlePageCount; ++page) {
    if (pageMask & (1U << page)) selected[count++] = static_cast<IdlePage>(page);
  }
  switch (selected[(idleMs / 5000U) % count]) {
    case IdlePage::Home: home(true); break;
    case IdlePage::Climate: detail(Detail::Climate, true); break;
    case IdlePage::Outputs: detail(Detail::Outputs, true); break;
    case IdlePage::Fans: detail(Detail::Fans, true); break;
    case IdlePage::AirValues: calculatedClimate(oled.width() >= 128, 1, true); break;
    case IdlePage::Count: break;
  }
}

void loop(bool synchronousBoot) {
  using Flush = GrovaSSD1317::Flush;
  const bool displayWasReady = ready;
  founderOutputTest::loop();
  discardStaleReview(millis());
  updateClimate();
  const bool setup = wifiOTA_provisioningActive();
  if (setup) {
    lastInputAt = millis();
  }
  if (preparing) {
    founderBus::Scope bus;
    if (!bus) return;
    const Flush result = oled.flush(PagesPerLoop);
    preparing = result == Flush::Pending;
    powerOnPending = result == Flush::Complete;
    if (powerOnPending) preparedAt = millis();
    return;
  }
  if (powerOnPending && millis() - preparedAt >= GrovaSSD1317::PowerOnDelayMs) {
    founderBus::Scope bus;
    if (bus) {
      powerOnPending = false;
      ready = oled.setPower(true);
    }
  } else if (!ready && !powerOnPending && millis() - probeAt >= 10000) {
    probeAt = millis();
    founderBus::Scope bus;
    if (bus) {
      activeAddress = founderBus::probe(0x3C) ? 0x3C : founderBus::probe(0x3D) ? 0x3D : 0;
      if (activeAddress) {
        if (synchronousBoot) {
          ready = oled.begin(activeAddress, rowOffset, panel->profile);
        } else {
          preparing = oled.prepare(activeAddress, rowOffset, panel->profile);
        }
      }
    }
  }
  if (ready && !displayWasReady) {
    panelOff = false;
    framePending = false;
    brightnessPending = brightness != 2;
    welcome.found(millis());
  }
  const uint32_t now = millis();
  const bool idle = !setup && idleDue(now);
  const bool showWarning = ready && idleWarning(now, idle);
  const bool screenOff = idle && idleMode == IdleMode::Off && !showWarning;
  const bool showingWelcome = welcome.active(now);
  const uint32_t interval = showingWelcome ? founderBoot::FrameMs :
                            lastFrameWelcome ? 0 : idle ? 250 : 500;
  if (screenOff && panelOff) framePending = false;
  if (!ready || (screenOff && panelOff) ||
      (!framePending && now - drawAt < interval && !panelOff)) {
    return;
  }
  if (!framePending) drawAt = now;
  founderBus::Scope bus;
  if (!bus || !founderBus::probe(activeAddress)) {
    founderOutputTest::stop();
    if (bus) {
      ready = false;
      framePending = false;
    }
    return;
  }
  if (screenOff) {
    framePending = false;
    panelOff = oled.setPower(false);
    ready = panelOff;
    founderOutputTest::stop();
    return;
  }

  if (brightnessPending) {
    if (!oled.setContrast(brightness)) {
      ready = false;
      framePending = false;
      founderOutputTest::stop();
      return;
    }
    brightnessPending = false;
  }
  const uint32_t renderStarted = esp_timer_get_time();
  if (!framePending) {
    pendingPrompt = Prompt::None;
    oled.clearDisplay();
    lastFrameWelcome = showingWelcome;
    if (showingWelcome) {
      founderBoot::draw(oled, welcome.elapsed(now), LeftInset);
    } else if (idle) {
      const uint32_t idleMs = now - lastInputAt - IdleTimeoutMs;
      if (showWarning) warning();
      else if (idleMode == IdleMode::Carousel) carousel(idleMs);
      else saver(idleMs);
    } else if (setup) {
      accessPointDetails(true);
    } else {
      switch (screen) {
        case Screen::Home: home(); break;
        case Screen::Menu: menu(); break;
        case Screen::Detail: detail(detailPage); break;
        case Screen::Operation: operation(); break;
        case Screen::ConfirmOperation: operationReview(); break;
        case Screen::Devices: deviceList(); break;
        case Screen::Device: deviceScreen(); break;
        case Screen::Settings:
          list(word(panel::Settings), settingsItems, SettingsCount, subSelection);
          footer(word(panel::TurnPress));
          break;
        case Screen::Language: {
          const char* choices[] = {word(panel::Back), "English", "Deutsch"};
          list(word(panel::Language), choices, 3, idleSelection, german ? 2 : 1);
          footer(idleSaveFailed ? word(panel::SaveError) : word(panel::PressSave));
          break;
        }
        case Screen::Brightness: brightnessScreen(); break;
        case Screen::CarouselSettings: carouselSettings(); break;
        case Screen::Service: {
          list(word(panel::Service), serviceItems, 4, subSelection);
          footer(word(panel::TurnPress));
          break;
        }
        case Screen::IdleSettings: idleSettings(); break;
        case Screen::TestPorts: testPorts(); break;
        case Screen::TestLevel: testLevel(); break;
      }
    }
  }
  const uint32_t flushStarted = esp_timer_get_time();
  const Flush result = synchronousBoot ? (oled.display() ? Flush::Complete : Flush::Failed)
                                       : oled.flush(PagesPerLoop);
  founderApp::recordOledFrame(framePending ? 0 : flushStarted - renderStarted,
                            uint32_t(esp_timer_get_time()) - flushStarted, result != Flush::Failed);
  framePending = result == Flush::Pending;
  if (framePending) return;
  if (result == Flush::Failed || (panelOff && !oled.setPower(true))) {
    ready = false;
    founderOutputTest::stop();
  }
  visiblePrompt = ready ? pendingPrompt : Prompt::None;
  panelOff = false;
}
}  // namespace founderDisplay
