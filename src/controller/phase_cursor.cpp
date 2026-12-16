#include "controller/phase_cursor.h"
#include "controller/local_records.h"

#include <esp_timer.h>
#include "controller/profile_bindings.h"
#include "controller/storage_checksum.h"
#include "controller/storage_readback.h"

namespace founderPhases {
namespace {
constexpr char Key[] = "phase-cursor";
constexpr unsigned MaxPhases = 16;
constexpr uint64_t Second = 1000000;
constexpr uint64_t MaxTime = uint64_t(UINT32_MAX) * Second;

// Only metadata lives here. The cursor has no output or schedule reference.
struct Phase {
  uint32_t minimum;
  char name[49];
  uint8_t reserved[3];
};
struct Record {
  uint32_t checksum;
  uint8_t schema, count, position, reserved;
  uint32_t revision, seconds, fraction;
  char profile[49], version[41];
  uint8_t padding[2];
  Phase phases[MaxPhases];
};
static_assert(offsetof(Record, seconds) == 12 && offsetof(Record, phases) == 112 && sizeof(Phase) == 56,
              "Phase cursor storage layout");
Record saved{};
bool ready, armed, counting;
uint32_t generation;
uint64_t activeUs;
int64_t started;

size_t storedSize(unsigned count) {
  return count ? offsetof(Record, phases) + count * sizeof(Phase) : offsetof(Record, seconds);
}

uint32_t checksum(const Record& record) {
  const auto* bytes = reinterpret_cast<const uint8_t*>(&record);
  return founderStorage::bytesChecksum(bytes + 4, storedSize(record.count) - 4);
}

bool valid(const Record& record) {
  if (record.schema != 1 || record.reserved || record.padding[0] || record.padding[1] ||
      !record.revision || record.count > MaxPhases || record.fraction >= Second ||
      (record.seconds == UINT32_MAX && record.fraction) || checksum(record) != record.checksum) return false;
  if (!record.count) return !record.position && !record.seconds && !record.fraction;
  if (record.position >= record.count || !memchr(record.profile, 0, sizeof(record.profile)) ||
      !memchr(record.version, 0, sizeof(record.version)) ||
      !founderProfile::validPlanIdentity(JsonString(record.profile), JsonString(record.version))) return false;
  for (unsigned i = 0; i < record.count; ++i) {
    const auto& phase = record.phases[i];
    const char* name = phase.name;
    if (phase.reserved[0] || phase.reserved[1] || phase.reserved[2] ||
        !memchr(name, 0, sizeof(phase.name)) || phase.minimum > 366U * 86400U ||
        !founderProfile::validPlanIdentity(JsonString(name), JsonString(record.version))) return false;
    for (unsigned j = 0; j < i; ++j) if (!strcmp(record.phases[j].name, name)) return false;
  }
  return true;
}

uint64_t durableTime() { return uint64_t(saved.seconds) * Second + saved.fraction; }

uint64_t elapsed() {
  if (!counting) return activeUs;
  const auto now = esp_timer_get_time();
  if (now <= started) return activeUs;
  const uint64_t delta = uint64_t(now - started);
  return delta >= MaxTime - activeUs ? MaxTime : activeUs + delta;
}

void bump() {
  if (generation != UINT32_MAX) ++generation;
}
}  // namespace

void begin(Preferences& storage, bool available) {
  saved = {};
  armed = counting = false;
  generation = activeUs = 0;
  using founderStorage::KeyState;
  const auto state = available ? founderStorage::probeKey(storage, Key) : KeyState::Inconsistent;
  ready = state == KeyState::Missing;
  if (state != KeyState::Present) return;
  const auto size = storage.getBytesLength(Key);
  ready = size >= storedSize(0) && size <= sizeof(saved) &&
          storage.getBytes(Key, &saved, size) == size && size == storedSize(saved.count) && valid(saved);
  if (ready) activeUs = durableTime();
  else saved = {};
}

void operating(bool running) {
  const bool enabled = ready && armed && saved.count && running;
  if (enabled == counting) return;
  if (enabled) started = esp_timer_get_time();
  else activeUs = elapsed();
  counting = enabled;
  bump();
}

void appendRecord(JsonObject target) {
  founderStorage::appendRecord(target, "profile_phase", ready, saved);
}

void append(JsonObject target) {
  target["settings_ok"] = ready;
  if (!ready) return;
  target["revision"] = saved.revision;
  target["generation"] = generation;
  target["count"] = saved.count;
  if (!saved.count) return;
  const auto position = saved.position;
  const auto time = elapsed();
  target["profile_id"] = saved.profile;
  target["profile_version"] = saved.version;
  target["position"] = position;
  target["id"] = saved.phases[position].name;
  if (position + 1 < saved.count) target["next_id"] = saved.phases[position + 1].name;
  target["minimum_active_s"] = saved.phases[position].minimum;
  target["active_s"] = uint32_t(time / Second);
  target["saved_active_s"] = saved.seconds;
  target["unsaved"] = time != durableTime();
  target["armed"] = armed;
  target["counting"] = counting;
}

Result change(Preferences& storage, JsonObjectConst request) {
  const size_t fields = 6 + !request["cmd_id"].isUnbound() + !request["expires_at_s"].isUnbound();
  if (!ready || counting || saved.revision == UINT32_MAX || generation == UINT32_MAX ||
      !request["confirm"].is<bool>() || !request["confirm"].as<bool>() ||
      !request["expected_revision"].is<uint32_t>() || request["expected_revision"] != saved.revision ||
      !request["expected_generation"].is<uint32_t>() || request["expected_generation"] != generation)
    return Result::Invalid;
  const auto action = request["action"].as<JsonString>();
  if (!action || action.size() != strlen(action.c_str())) return Result::Invalid;
  const bool install = !strcmp(action.c_str(), "install");
  if (request.size() != fields + (install ? 3 : 0)) return Result::Invalid;
  if (!strcmp(action.c_str(), "arm")) {
    if (armed || !saved.count) return Result::Invalid;
    armed = true;
    bump();
    return Result::Saved;
  }
  Record next{};
  if (install) {
    const auto id = request["profile_id"].as<JsonString>(), version = request["profile_version"].as<JsonString>();
    const auto phases = request["phases"].as<JsonArrayConst>();
    if (saved.count || !founderProfile::validPlanIdentity(id, version) || !founderProfile::validPhasePlan(phases))
      return Result::Invalid;
    strcpy(next.profile, id.c_str());
    strcpy(next.version, version.c_str());
    for (auto phase : phases) {
      auto& entry = next.phases[next.count++];
      strcpy(entry.name, phase["id"].as<const char*>());
      entry.minimum = uint32_t(phase["minimum_active_s"].as<double>());
    }
  } else if (!saved.count) {
    return Result::Invalid;
  } else if (!strcmp(action.c_str(), "save")) {
    if (activeUs == durableTime()) return Result::Invalid;
    next = saved;
    next.seconds = activeUs / Second;
    next.fraction = activeUs % Second;
  } else if (!strcmp(action.c_str(), "next")) {
    if (!armed || saved.position + 1 >= saved.count || activeUs / Second < saved.phases[saved.position].minimum)
      return Result::Invalid;
    next = saved;
    ++next.position;
    next.seconds = next.fraction = 0;
  } else if (strcmp(action.c_str(), "clear")) {
    return Result::Invalid;
  }
  next.schema = 1;
  next.revision = saved.revision + 1;
  next.checksum = checksum(next);
  const auto result = founderStorage::writeVerified(storage, Key, &next, storedSize(next.count));
  if (result == founderStorage::StorageWrite::Unverified) ready = armed = false;
  if (result != founderStorage::StorageWrite::Confirmed) return Result::Storage;
  saved = next;
  activeUs = durableTime();
  armed = saved.count != 0;
  bump();
  return Result::Saved;
}
}  // namespace founderPhases
