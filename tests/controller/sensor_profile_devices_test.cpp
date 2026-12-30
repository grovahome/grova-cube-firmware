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
static Result submit(const char* action, unsigned id, unsigned port = 1) {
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
    describe(doc["profile"].to<JsonObject>(), p);
  }
  return change(storage, doc.as<JsonObjectConst>());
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
  assert(submit("test", 4, 4) == Result::Accepted);
  complete();
  assert(job.state == State::Done && job.value == 225 && submit("save", 4, 4) == Result::Accepted);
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
  Wire.rootTimeoutAddress = -1;
  run(3200);
  assert(signalRegistry_read(a.quantity).valid);
  JsonDocument remove;
  remove["cmd"] = "sensor_profile";
  remove["boot_session_id"] = "0123456789ABCDEF";
  remove["expected_revision"] = 2;
  remove["action"] = "remove";
  remove["source"] = a.source;
  assert(change(storage, remove.as<JsonObjectConst>()) == Result::Accepted);
  run(800);
  assert(!founderDevices::supportsReference(a) && !founderDevices::knowsInstance(a));
  assert(founderDevices::readInstance(b).value == 225);
  std::cout << "Runtime profiles: isolated scan, test, live install, history, loss, reboot and removal passed\n";
}
