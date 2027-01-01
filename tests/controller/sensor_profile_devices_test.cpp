// Exercise the production mux, scheduler, storage and signal publication together.
#include <cassert>
#include <iostream>

#include "controller/devices.cpp"

using namespace founderProfiles;
using founderDevices::SignalRef;
static uint32_t clockMs = 0;
unsigned long millis() { return clockMs; }
void delay(unsigned long) { assert(false); }
static Preferences storage;

static void run(unsigned steps) {
  for (unsigned i = 0; i < steps; ++i) {
    clockMs += 5;
    founderDevices::loop();
    assert(!Wire.mask);
  }
}
static void complete() {
  for (unsigned i = 0; i < 4000 && registry().job.state == State::Busy; ++i) run(1);
  assert(registry().job.state != State::Busy);
}
static Result submit(const char* action, unsigned id, unsigned port = 1, const Profile* profile = nullptr) {
  JsonDocument doc;
  doc["cmd"] = "sensor_profile";
  doc["boot_session_id"] = "0123456789ABCDEF";
  doc["expected_revision"] = registry().table.revision;
  doc["action"] = action;
  doc["id"] = id;
  if (strcmp(action, "scan")) {
    doc["channel"] = port;
    Profile p;
    strcpy(p.model, "GardenPhotometerExtended1234");
    p.address = Wire.testLuxAddress;
    p.bytes = 1;
    p.signal = SIGNAL_LIGHT_LUX;
    p.scale = 2;
    p.offset = 5;
    describe(doc["profile"].to<JsonObject>(), profile ? *profile : p);
  }
  return change(storage, doc.as<JsonObjectConst>());
}
static void checkLightConversion() {
  Profile light;
  strcpy(light.model, "BH1750");
  light.protocol = Protocol::BH1750;
  light.signal = SIGNAL_LIGHT_LUX;
  light.address = Wire.testLuxAddress = 0x23;
  Wire.testLuxMask = 1 << 7;
  // Neither a trial nor a regular measurement needs to reselect the port
  // during the 180 ms one-shot conversion, even with 5 ms scheduler turns.
  const auto waitForReading = [] {
    const auto before = Wire.testLuxSelections;
    for (unsigned i = 0; i < 500 && Wire.testLuxSelections == before; ++i) run(1);
    assert(Wire.testLuxSelections == before + 1);
    run(35);
    assert(Wire.testLuxSelections == before + 1);
    run(6);
    assert(Wire.testLuxSelections > before + 1);
  };
  assert(submit("test", 7, 7, &light) == Result::Accepted);
  waitForReading();
  assert(registry().job.state == State::Done && registry().job.value == 640);
  assert(submit("save", 7, 7, &light) == Result::Accepted);
  waitForReading();
  assert(founderDevices::readInstance({"BH1750@ch7/0x23", SIGNAL_LIGHT_LUX}).value == 640);
}
int main() {
  Wire.testLuxAddress = 0x31;
  Wire.testLuxMask = (1 << 1) | (1 << 4);
  Wire.sht[3] = true;
  storage.begin("founder-app", false);
  begin(storage, true);
  founderBus::begin();
  signalRegistry_begin();
  founderDevices::begin();
  const SignalRef a{"GardenPhotometerExtended1234@ch1/0x31", SIGNAL_LIGHT_LUX};
  const SignalRef b{"GardenPhotometerExtended1234@ch4/0x31", SIGNAL_LIGHT_LUX};
  auto& job = registry().job;

  assert(submit("scan", 1) == Result::Accepted);
  assert(submit("test", 2) == Result::Conflict);
  complete();
  assert(job.state == State::Done && job.count == 2);
  assert(job.found[0].channel == 1 && job.found[1].channel == 4 && job.found[1].address == 0x31);
  assert(Wire.shtReads && !testNvs::data.count("founder-app/i2c-profiles"));
  assert(submit("test", 2, 0) == Result::Accepted);
  complete();
  assert(job.state == State::Error && submit("save", 2, 0) == Result::Invalid);
  assert(submit("test", 3) == Result::Accepted);
  complete();
  assert(job.state == State::Done && job.value == 145);
  assert(!founderDevices::supportsReference(a) && !signalRegistry_read(a.quantity).valid);
  assert(submit("save", 3, 4) == Result::Invalid);
  assert(submit("save", 3) == Result::Accepted);
  run(700);
  assert(submit("test", 4, 4) == Result::Accepted);
  complete();
  const auto first = founderDevices::readInstance(a);
  assert(first.value == 145);
  assert(job.state == State::Done && job.value == 225 && submit("save", 4, 4) == Result::Accepted);
  run(1);
  assert(founderDevices::readInstance(a).sampledAtMs == first.sampledAtMs);
  assert(signalRegistry_read(a.quantity).value == 145);
  assert(founderDevices::readInstance(b).quality != grovaSignal::Quality::Valid);
  run(700);
  assert(founderDevices::supportsReference(a) && founderDevices::supportsReference(b));
  assert(!founderDevices::supportsReference({a.source, SIGNAL_DISTANCE_MM}));
  assert(founderDevices::readInstance(a).value == 145 && founderDevices::readInstance(b).value == 225);
  assert(signalRegistry_read(a.quantity).value == 145);
  String output;
  assert(founderDevices::appendJson(output) && output.indexOf(a.source) >= 0 && output.indexOf(b.source) >= 0);
  output = "";
  assert(founderDevices::descriptorJson(output, "cube", "boot"));
  JsonDocument doc;
  assert(!deserializeJson(doc, output.c_str()));
  assert(doc["sensor_profiles"]["items"].size() == 2);
  assert(doc["sensor_profiles"]["items"][1]["source"] == b.source);

  // A restart must restore both physical references before the first measurement.
  begin(storage, true);
  assert(founderDevices::supportsReference(a));
  founderDevices::begin();
  assert(founderDevices::readInstance(a).quality != grovaSignal::Quality::Valid);
  run(600);
  static unsigned seen = 0;
  founderDevices::forEachSignal(clockMs, [](const char*, SignalId id, const founderDevices::SignalSample& sample) {
    if (id == SIGNAL_LIGHT_LUX && sample.quality == grovaSignal::Quality::Valid) ++seen;
  });
  assert(seen == 2);
  Wire.testLuxMask = 1 << 4;
  run(3400);
  assert(founderDevices::readInstance(a).quality != grovaSignal::Quality::Valid);
  assert(signalRegistry_read(b.quantity).value == 225);
  Wire.testLuxMask |= 1 << 1;
  run(1600);
  assert(founderDevices::readInstance(a).value == 145);
  Wire.rootTimeoutAddress = Wire.testLuxAddress;
  run(5000);
  assert(!signalRegistry_read(a.quantity).valid);
  assert(submit("scan", 5) == Result::Accepted);
  complete();
  assert(job.state == State::Error);
  // A fault on a built-in address must not freeze the custom isolation check.
  const auto before = founderDevices::rootScanStatus();
  Wire.rootTimeoutAddress = 0x44;
  run(3200);
  const auto after = founderDevices::rootScanStatus();
  assert(after.transportFailures > before.transportFailures && after.completed == before.completed);
  assert(founderDevices::readInstance(a).value == 145);
  assert(signalRegistry_read(a.quantity).value == 145);
  // A previously clear address must also be rechecked after an aborted sweep.
  for (unsigned i = 0; i < 2200 && founderDevices::rootScanStatus().transportFailures == after.transportFailures; ++i)
    run(1);
  assert(founderDevices::rootScanStatus().transportFailures > after.transportFailures);
  Wire.rootTimeoutAddress = Wire.testLuxAddress;
  run(500);
  assert(!signalRegistry_read(a.quantity).valid);
  Wire.rootTimeoutAddress = -1;
  run(3000);
  assert(signalRegistry_read(a.quantity).valid);
  JsonDocument remove;
  remove["cmd"] = "sensor_profile";
  remove["boot_session_id"] = "0123456789ABCDEF";
  remove["expected_revision"] = 2;
  remove["action"] = "remove";
  remove["source"] = a.source;
  const auto retained = founderDevices::readInstance(b);
  assert(retained.value == 225);
  assert(change(storage, remove.as<JsonObjectConst>()) == Result::Accepted);
  run(1);
  assert(!founderDevices::supportsReference(a) && !founderDevices::knowsInstance(a));
  assert(founderDevices::readInstance(b).sampledAtMs == retained.sampledAtMs);
  assert(signalRegistry_read(b.quantity).value == 225);
  run(800);
  assert(founderDevices::readInstance(b).value == 225);
  // Reuse the first slot while the other channel continues to serve readings.
  assert(submit("test", 6) == Result::Accepted);
  complete();
  assert(submit("save", 6) == Result::Accepted);
  run(1);
  assert(founderDevices::readInstance(a).quality != grovaSignal::Quality::Valid);
  assert(founderDevices::readInstance(b).value == 225);
  // Remove the other module between first conversion and its scheduled publication.
  const auto* installed = founderDevices::findSignal(a);
  assert(installed);
  for (unsigned i = 0; i < 500 && !installed->sensor().pending(); ++i) run(1);
  assert(installed->sensor().pending());
  const auto conversionAt = clockMs;
  remove["expected_revision"] = registry().table.revision;
  remove["source"] = b.source;
  assert(change(storage, remove.as<JsonObjectConst>()) == Result::Accepted);
  run(100);
  assert(founderDevices::readInstance(a).value == 145);
  assert(founderDevices::readInstance(a).sampledAtMs == conversionAt);

  // A built-in timeout prevents the first inventory from completing.
  // Until a custom address is isolated, no downstream access is permitted.
  const auto bootScan = founderDevices::rootScanStatus();
  const auto climateReads = Wire.shtReads;
  Wire.rootTimeoutAddress = 0x44;
  Wire.testLuxRoot = true;
  Wire.timedOutMask = Wire.testLuxMask;
  founderDevices::begin();
  run(600);
  assert(founderDevices::rootScanStatus().transportFailures > bootScan.transportFailures);
  assert(founderDevices::findSignal(a)->profile().rootChecked);
  assert(!Wire.downstreamTimeouts && !signalRegistry_read(a.quantity).valid);
  Wire.testLuxRoot = false;
  Wire.mux = false;
  run(2400);
  assert(!founderBus::hasMux() && !Wire.downstreamTimeouts && !signalRegistry_read(a.quantity).valid);
  assert(!founderDevices::findSignal(a)->profile().rootChecked);
  Wire.mux = true;
  Wire.timedOutMask = 0;
  run(2600);
  assert(founderDevices::rootScanStatus().completed == bootScan.completed && Wire.shtReads == climateReads);
  assert(founderDevices::readInstance(a).value == 145 && signalRegistry_read(a.quantity).valid);
  checkLightConversion();
  std::cout << "Runtime profiles: isolated scan, test, live install, history, loss, reboot and removal passed\n";
}
