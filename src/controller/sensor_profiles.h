#pragma once

#include "controller/devices.h"
#include "controller/json_response.h"
#include "controller/sensor_profile_json.h"
#include "controller/storage_checksum.h"
#include "controller/storage_readback.h"

namespace founderProfiles {
constexpr unsigned Capacity = 4;
constexpr uint32_t TestLifetimeMs = 120000;
constexpr char StorageKey[] = "i2c-profiles";
struct Entry {
  Profile profile{};
  uint32_t channel = UINT32_MAX;
  bool active() const { return channel != UINT32_MAX; }
  void source(char (&out)[founderDevices::SourceIdBytes]) const {
    snprintf(out, sizeof(out), "%s@ch%u/0x%02X", profile.model, unsigned(channel), profile.address);
  }
};
struct Table {
  uint32_t version = 1, revision = 0;
  Entry entries[Capacity]{};
  uint32_t checksum = 0;

  uint32_t digest() const { return founderStorage::bytesChecksum(this, offsetof(Table, checksum)); }
  bool used(unsigned channel, uint8_t address) const {
    for (const auto& e : entries)
      if (e.channel == channel && e.profile.address == address) return true;
    return false;
  }
  bool intact() const {
    if (version != 1 || !revision || checksum != digest()) return false;
    for (const auto& e : entries) {
      if (!e.active()) continue;
      if (e.channel >= founderDevices::catalog::ChannelCount || !valid(e.profile)) return false;
      for (const auto& other : entries) {
        if (&other == &e) break;
        if (other.channel == e.channel && other.profile.address == e.profile.address) return false;
      }
    }
    return true;
  }
};
static_assert(sizeof(Table) == 220, "Migrate the saved sensor table before changing its layout");

enum class State { Idle, Busy, Done, Error };
struct Job {
  uint32_t id = 0, started = 0;
  State state = State::Idle;
  bool scan = false;
  Entry target;
  float value = NAN;
  struct Found { uint8_t channel, address; };
  static constexpr unsigned Limit = 16;
  Found found[Limit]{};
  unsigned count = 0;
  bool truncated = false;

  void expire(uint32_t now) {
    if ((state == State::Busy && uint32_t(now - started) > (scan ? 40000U : 10000U)) ||
        (state == State::Done && !scan && uint32_t(now - started) > TestLifetimeMs)) state = State::Error;
  }
};
struct Registry {
  Table table;
  bool ready = false;
  Job job;
};
inline Registry& registry() {
  static Registry data;
  return data;
}

inline void begin(Preferences& storage, bool available) {
  auto& data = registry();
  data = Registry{};
  if (!available) return;
  const auto key = founderStorage::probeKey(storage, StorageKey);
  data.ready = key == founderStorage::KeyState::Missing;
  if (key != founderStorage::KeyState::Present) return;
  Table saved;
  if (storage.getBytesLength(StorageKey) == sizeof(saved) &&
      storage.getBytes(StorageKey, &saved, sizeof(saved)) == sizeof(saved) && saved.intact()) {
    data.table = saved;
    data.ready = true;
  }
}

inline bool supports(founderDevices::SignalRef ref) {
  const auto& data = registry();
  if (!data.ready || !ref.source) return false;
  for (const auto& e : data.table.entries) {
    if (!e.active() || e.profile.signal != ref.quantity) continue;
    char source[founderDevices::SourceIdBytes];
    e.source(source);
    if (!strcmp(source, ref.source)) return true;
  }
  return false;
}

enum class Result { Accepted, Invalid, Storage, Conflict };
inline Result change(Preferences& storage, JsonObjectConst request) {
  auto& data = registry();
  auto& job = data.job;
  const uint32_t now = millis();
  job.expire(now);
  const bool reset = request["action"] == "reset";
  if (!data.ready && !reset) return Result::Storage;
  if (!request["expected_revision"].is<uint32_t>() ||
      request["expected_revision"].as<uint32_t>() != data.table.revision ||
      job.state == State::Busy) return Result::Conflict;
  if (request["boot_session_id"].isUnbound() || request["cmd"] != "sensor_profile" ||
      data.table.revision == UINT32_MAX) return Result::Invalid;
  const auto action = request["action"].as<JsonString>();
  if (!action || strlen(action.c_str()) != action.size()) return Result::Invalid;
  const size_t common = 4 + !request["cmd_id"].isUnbound() + !request["expires_at_s"].isUnbound();
  Table next = data.table;
  if (reset) {
    if (data.ready || request.size() != common + 1 ||
        !request["confirm"].is<bool>() || !request["confirm"].as<bool>()) return Result::Invalid;
    for (auto& e : next.entries) e = Entry{};
  } else if (action == "remove") {
    const auto source = request["source"].as<JsonString>();
    if (request.size() != common + 1 || !source || strlen(source.c_str()) != source.size()) return Result::Invalid;
    Entry* match = nullptr;
    for (auto& e : next.entries) {
      if (!e.active()) continue;
      char key[founderDevices::SourceIdBytes];
      e.source(key);
      if (!strcmp(source.c_str(), key)) match = &e;
    }
    if (!match) return Result::Invalid;
    *match = Entry{};
  } else {
    if (!request["id"].is<uint32_t>() || !request["id"].as<uint32_t>()) return Result::Invalid;
    const uint32_t id = request["id"];
    const bool scan = action == "scan";
    Entry input;
    Entry* slot = nullptr;
    if (scan) {
      if (request.size() != common + 1) return Result::Invalid;
    } else {
      if (request.size() != common + 3 || !request["channel"].is<unsigned>() ||
          request["channel"].as<unsigned>() >= founderDevices::catalog::ChannelCount ||
          !parse(request["profile"].as<JsonObjectConst>(), input.profile)) return Result::Invalid;
      input.channel = request["channel"];
      if (next.used(input.channel, input.profile.address)) return Result::Conflict;
      for (auto& e : next.entries) if (!e.active()) { slot = &e; break; }
      if (!slot) return Result::Conflict;
    }
    if (scan || action == "test") {
      if (job.id == id) return Result::Conflict;
      job = Job{};
      job.id = id;
      job.started = now;
      job.state = State::Busy;
      job.scan = scan;
      job.target = input;
      return Result::Accepted;
    }
    // Never install a merely probed address or an edited/expired trial.
    if (!(action == "save") || job.id != id || job.state != State::Done || job.scan ||
        !isfinite(job.value) || input.channel != job.target.channel ||
        !same(input.profile, job.target.profile)) return Result::Invalid;
    *slot = input;
  }
  ++next.revision;
  next.checksum = next.digest();
  const auto written = founderStorage::writeVerified(storage, StorageKey, &next, sizeof(next));
  if (written != founderStorage::StorageWrite::Confirmed) {
    if (written == founderStorage::StorageWrite::Unverified) {
      data.ready = false;
      job = Job{};
    }
    return Result::Storage;
  }
  data.table = next;
  data.ready = true;
  job = Job{};
  return Result::Accepted;
}

// ArduinoJson writes floats with six decimal places, losing factors such as
// 1/256. Use nine significant digits for the two saved calibration numbers.
// This is only for outgoing JSON. In-memory profiles retain numeric fields.
inline bool writeCalibration(JsonVariant field, float value) {
  if (!isfinite(value)) return false;
  char number[20];
  const int count = snprintf(number, sizeof(number), "%.8e", double(value));
  return count > 0 && size_t(count) < sizeof(number) && field.set(serialized(number));
}

inline bool appendProfiles(String& output) {
  const auto& data = registry();
  JsonDocument doc;
  doc["capacity"] = Capacity;
  doc["revision"] = data.table.revision;
  doc["ready"] = data.ready;
  auto items = doc["items"].to<JsonArray>();
  if (data.ready) for (const auto& e : data.table.entries) {
    if (!e.active()) continue;
    auto item = items.add<JsonObject>();
    item["channel"] = e.channel;
    char key[founderDevices::SourceIdBytes];
    e.source(key);
    item["source"] = key;
    auto profile = item["profile"].to<JsonObject>();
    describe(profile, e.profile);
    if (e.profile.protocol == Protocol::Register &&
        (!writeCalibration(profile["scale"], e.profile.scale) ||
         !writeCalibration(profile["offset"], e.profile.offset))) return false;
  }
  const auto& job = data.job;
  auto result = doc["job"].to<JsonObject>();
  result["id"] = job.id;
  result["state"] = job.state == State::Idle ? "idle" : job.state == State::Busy ? "busy" :
                    job.state == State::Done ? "done" : "error";
  if (job.state == State::Done) {
    if (job.scan) {
      auto found = result["found"].to<JsonArray>();
      for (unsigned i = 0; i < job.count; ++i) {
        auto row = found.add<JsonObject>();
        row["channel"] = job.found[i].channel;
        row["address"] = job.found[i].address;
      }
      result["truncated"] = job.truncated;
    } else result["value"] = job.value;
  }
  if (doc.overflowed() || !output.concat(",\"sensor_profiles\":")) return false;
  return founderJson::appendObject(output, doc);
}
}  // namespace founderProfiles
