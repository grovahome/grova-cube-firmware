#include <cassert>
#include <fstream>
#include <iostream>

#include "controller/sensor_profiles.h"

using namespace founderProfiles;

static uint32_t now = UINT32_MAX - 500;
unsigned long millis() { return now; }
void delay(unsigned long) { assert(false); }

static Preferences storage;
static const std::string key = std::string("founder-app/") + StorageKey;
static constexpr founderDevices::SignalRef room{"Room1@ch0/0x31", SIGNAL_CLIMATE_TEMPERATURE_C};

static JsonDocument request(const char* action, unsigned id, unsigned channel = 0) {
  JsonDocument doc;
  doc["cmd"] = "sensor_profile";
  doc["action"] = action;
  doc["expected_revision"] = registry().table.revision;
  doc["boot_session_id"] = "0123456789abcdef";
  if (!strcmp(action, "remove")) {
    doc["source"] = room.source;
    return doc;
  }
  doc["id"] = id;
  if (!strcmp(action, "scan")) return doc;
  doc["channel"] = channel;
  Profile p;
  strcpy(p.model, "Room1");
  p.address = 0x31;
  p.signal = room.quantity;
  p.bytes = 2;
  p.reg = 1;
  p.scale = 0.125;
  p.isSigned = 1;
  describe(doc["profile"].to<JsonObject>(), p);
  return doc;
}

static Result apply(const JsonDocument& command) {
  return change(storage, command.as<JsonObjectConst>());
}

static JsonDocument descriptor() {
  String data = "{\"v\":1";
  assert(appendProfiles(data) && data.concat("}"));
  JsonDocument doc;
  assert(founderJson::readStrictObject(data, doc));
  assert(doc["v"] == 1 && doc["sensor_profiles"]["capacity"] == Capacity);
  return doc;
}

// The driver test supplies real register reads. Here isolate the storage
// boundary by completing exactly the pending operation, without using Wire.
static void measured(unsigned id, unsigned channel = 0) {
  assert(apply(request("test", id, channel)) == Result::Accepted);
  auto& job = registry().job;
  assert(job.state == State::Busy && !job.scan && job.id == id);
  job.value = 23.5f;
  job.state = State::Done;
}

// Values sent by JSON.stringify after converting both fields with Math.fround.
static void calibrationRoundTrip(unsigned channel, const char* json, float scale, float offset) {
  JsonDocument input;
  assert(founderJson::readStrictObject(json, strlen(json), input));
  auto command = request("test", 30 + channel, channel);
  command["profile"]["scale"] = input["scale"];
  command["profile"]["offset"] = input["offset"];
  assert(apply(command) == Result::Accepted);
  auto& job = registry().job;
  assert(job.target.profile.scale == scale && job.target.profile.offset == offset);
  job.value = 22;
  job.state = State::Done;
  command["action"] = "save";
  assert(apply(command) == Result::Accepted);
  begin(storage, true);
  auto doc = descriptor();
  Profile exported;
  assert(parse(doc["sensor_profiles"]["items"][channel]["profile"], exported));
  assert(exported.scale == scale && exported.offset == offset);
}

// NVS bytes written by the .591 test/save path at 29db735, in the order
// below on channels 0..3. Never recreate the reference with the candidate.
static void checkExistingProfiles() {
  std::ifstream input("tests/controller/fixtures/sensor-profiles-591.hex");
  std::string hex;
  assert(input >> hex && hex.size() == 2 * 220);
  auto& bytes = testNvs::data[key];
  for (size_t i = 0; i < hex.size(); i += 2)
    bytes.push_back(uint8_t(std::stoul(hex.substr(i, 2), nullptr, 16)));
  const auto original = bytes;
  begin(storage, true);
  assert(registry().ready && registry().table.revision == 4);
  const auto snapshot = descriptor();
  unsigned channel = 0;
  for (auto model : {"BH1750", "LM75B", "MCP9808", "TMP102"}) {
    std::ifstream file(std::string("profiles/sensors/") + model + ".grovasensor");
    assert(file);
    const std::string json{std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
    JsonDocument doc;
    Profile shipped, exported;
    assert(founderJson::readStrictObject(json.c_str(), json.size(), doc));
    assert(parse(doc.as<JsonObjectConst>(), shipped));
    const auto item = snapshot["sensor_profiles"]["items"][channel];
    assert(item["channel"] == channel && parse(item["profile"], exported));
    assert(same(shipped, exported));
    ++channel;
  }
  assert(testNvs::data.at(key) == original);
  testNvs::data.erase(key);
  std::cout << "Founder .591 sensor profiles: all four ports, measurement definitions and calibration preserved\n";
}

int main() {
  auto& data = registry();
  auto& job = data.job;
  assert(storage.begin("founder-app"));
  checkExistingProfiles();
  begin(storage, false);
  assert(!data.ready && apply(request("scan", 1)) == Result::Storage);
  begin(storage, true);
  assert(data.ready && data.table.revision == 0 && !supports(room));
  assert(apply(request("save", 1)) == Result::Invalid);
  assert(apply(request("test", 0)) == Result::Invalid);
  assert(apply(request("test", 1, 8)) == Result::Invalid);
  auto bad = request("test", 1);
  bad.remove("boot_session_id");
  assert(apply(bad) == Result::Invalid);
  bad = request("test", 1);
  bad["extra"] = true;
  assert(apply(bad) == Result::Invalid);
  bad = request("test", 1);
  bad["profile"]["write"] = 2;
  assert(apply(bad) == Result::Invalid);
  bad = request("scan", 1);
  bad["channel"] = 2;
  assert(apply(bad) == Result::Invalid);

  assert(apply(request("scan", 1)) == Result::Accepted && job.scan);
  assert(apply(request("test", 2)) == Result::Conflict);
  job.found[job.count++] = {3, 0x23};
  job.state = State::Done;
  auto doc = descriptor();
  auto found = doc["sensor_profiles"]["job"]["found"].as<JsonArrayConst>();
  assert(found.size() == 1 && found[0]["channel"] == 3 && found[0]["address"] == 0x23);
  assert(apply(request("save", 1)) == Result::Invalid);
  assert(apply(request("test", 1)) == Result::Conflict);

  // Test expiry across a millis() wrap. A later scan also times out independently.
  measured(2);
  now += TestLifetimeMs + 1;
  assert(apply(request("save", 2)) == Result::Invalid && job.state == State::Error);
  assert(apply(request("scan", 3)) == Result::Accepted);
  now += 40001;
  job.expire(now);
  assert(job.state == State::Error);
  assert(apply(request("test", 4)) == Result::Accepted);
  now += 10001;
  job.expire(now);
  assert(job.state == State::Error);

  measured(5);
  assert(descriptor()["sensor_profiles"]["job"]["value"] == 23.5);
  assert(apply(request("save", 4)) == Result::Invalid);
  assert(apply(request("save", 5, 1)) == Result::Invalid);
  bad = request("save", 5);
  bad["profile"]["offset"] = 1;
  assert(apply(bad) == Result::Invalid);
  job.value = NAN;
  assert(apply(request("save", 5)) == Result::Invalid);
  assert(!testNvs::writeAttempts);
  job.value = 23.5;
  auto save = request("save", 5);
  testNvs::failWrites = true;
  assert(apply(save) == Result::Storage && data.ready && !supports(room));
  testNvs::failWrites = false;
  assert(apply(save) == Result::Accepted && supports(room));
  assert(apply(save) == Result::Conflict);  // Original revision is now stale.
  assert(data.table.revision == 1 && data.table.intact() && job.state == State::Idle);
  begin(storage, true);
  assert(data.ready && supports(room) && !supports({nullptr, room.quantity}));
  assert(!supports({room.source, SIGNAL_LIGHT_LUX}) && !supports({"Room1@ch2/0x31", room.quantity}));
  assert(apply(request("test", 6)) == Result::Conflict);
  auto itemList = descriptor();
  auto items = itemList["sensor_profiles"]["items"].as<JsonArrayConst>();
  Profile exported;
  assert(items.size() == 1 && items[0]["channel"] == 0 && items[0]["source"] == room.source);
  assert(parse(items[0]["profile"], exported) && same(exported, data.table.entries[0].profile));
  String partial;
  testString::appendLimit = 80;
  assert(!appendProfiles(partial));
  testString::appendLimit = testString::NoLimit;

  // Same address on different isolated channels, through the full registry.
  for (unsigned i = 1; i < Capacity; ++i) {
    measured(10 + i, i);
    assert(apply(request("save", 10 + i, i)) == Result::Accepted);
  }
  assert(apply(request("test", 20, Capacity)) == Result::Conflict);
  auto full = descriptor();
  assert(full["sensor_profiles"]["items"].size() == Capacity);
  auto remove = request("remove", 0);
  remove["source"] = "Room1@ch7/0x31";
  assert(apply(remove) == Result::Invalid);
  remove = request("remove", 0);
  testNvs::failWrites = true;
  assert(apply(remove) == Result::Storage && supports(room));
  testNvs::failWrites = false;
  testNvs::failCommitKey = key;
  assert(apply(remove) == Result::Storage && !data.ready && !supports(room));
  assert(apply(remove) == Result::Storage);
  assert(descriptor()["sensor_profiles"]["items"].size() == 0);
  testNvs::failCommitKey.clear();
  begin(storage, true);
  assert(data.ready && !supports(room) && data.table.revision == Capacity + 1);
  measured(21);
  assert(apply(request("save", 21)) == Result::Accepted && supports(room));
  assert(apply(request("remove", 0)) == Result::Accepted && !supports(room));
  begin(storage, true);
  assert(!supports(room) && data.table.intact());

  // Fail closed even if the length and checksum are right but assignments collide.
  auto saved = data.table;
  saved.entries[0] = saved.entries[1];
  saved.checksum = saved.digest();
  assert(!saved.intact());
  saved.entries[0].channel = 0;
  saved.entries[0].profile.address = 0x70;
  saved.checksum = saved.digest();
  assert(!saved.intact());
  testNvs::missKeyOnce = key;
  begin(storage, true);
  assert(!data.ready);
  testNvs::failReadKey = key;
  begin(storage, true);
  assert(!data.ready);
  testNvs::failReadKey.clear();
  auto& bytes = testNvs::data.at(key);
  bytes.back() ^= 1;
  begin(storage, true);
  assert(!data.ready);
  bytes.pop_back();
  begin(storage, true);
  assert(!data.ready);
  auto reset = request("scan", 1);
  reset["action"] = "reset";
  reset.remove("id");
  assert(apply(reset) == Result::Invalid);
  reset["confirm"] = true;
  assert(apply(reset) == Result::Accepted);
  begin(storage, true);
  assert(data.ready && data.table.revision == 1 && !supports(room));
  reset["expected_revision"] = 1;
  assert(apply(reset) == Result::Invalid);
  calibrationRoundTrip(0, R"({"scale":0.00390625,"offset":-0.0078125})", 1.0f / 256, -1.0f / 128);
  calibrationRoundTrip(1, R"({"scale":-0.0000152587890625,"offset":0.0009765625})", -1.0f / 65536, 1.0f / 1024);
  calibrationRoundTrip(2, R"({"scale":0.15000000596046448,"offset":-0.012500000186264515})", 0.15f, -0.0125f);
  std::cout << "Runtime sensor profile persistence: revisions, expiry, capacity and NVS faults passed\n";
}
