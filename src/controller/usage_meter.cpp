#include "controller/usage_meter.h"
#include "controller/local_records.h"

#include "boards/grova_core_s3.h"
#include "controller/equipment.h"
#include "controller/storage_checksum.h"
#include "controller/storage_readback.h"
#include "controller/timed_digital.h"

namespace founderUsage {
namespace {
constexpr char Key[] = "usage-meters";
enum class Unit : uint32_t { None, Energy, Volume };
struct Meter {
  uint64_t onMs;
  uint32_t starts, equipment, fingerprint, rate, threshold;
  Unit unit;
};
struct Table {
  Meter ports[3];
  uint32_t schema, revision, reserved, checksum;
};
static_assert(sizeof(Meter) == 32 && sizeof(Table) == 112, "Usage meter record");
struct Window {
  bool active;
  CommandUsage baseline;
};
Table saved{};
Window windows[3]{};
bool ready;

uint32_t checksum(const Table& table) {
  return founderStorage::bytesChecksum(&table, offsetof(Table, checksum));
}
bool valid(const Table& table) {
  if (table.schema != 1 || !table.revision || table.reserved || table.checksum != checksum(table)) return false;
  for (const auto& port : table.ports) {
    if (port.unit == Unit::None) {
      const Meter empty{};
      if (memcmp(&port, &empty, sizeof(port))) return false;
    } else if ((port.unit != Unit::Energy && port.unit != Unit::Volume) || !port.rate || !port.threshold ||
               port.onMs >= (uint64_t(1) << 53) || port.starts == UINT32_MAX ||
               (port.onMs && !port.starts)) return false;
  }
  return true;
}

bool sameLoad(unsigned index, const Meter& port) {
  uint32_t fingerprint;
  return founderEquipment::localRevision() == port.equipment &&
         founderEquipment::fixedRateLoad(index, port.unit == Unit::Volume) &&
         founderEquipment::releaseFingerprint(fingerprint) && fingerprint == port.fingerprint;
}

bool text(JsonVariantConst value, const char* name) {
  const auto field = value.as<JsonString>();
  return field && field.size() == strlen(name) && !memcmp(field.c_str(), name, field.size());
}
}  // namespace

void begin(Preferences& storage, bool available) {
  saved = {};
  for (auto& window : windows) window = {};
  using founderStorage::KeyState;
  const auto state = available ? founderStorage::probeKey(storage, Key) : KeyState::Inconsistent;
  ready = state == KeyState::Missing;
  if (state != KeyState::Present) return;
  ready = storage.getBytesLength(Key) == sizeof(saved) &&
          storage.getBytes(Key, &saved, sizeof(saved)) == sizeof(saved) && valid(saved);
  if (!ready) saved = {};
}

void appendRecord(JsonObject target) {
  founderStorage::appendRecord(target, "usage_meters", ready, saved);
}

void append(JsonObject report) {
  report["settings_ok"] = ready;
  if (!ready) return;
  report["revision"] = saved.revision;
  auto entries = report["items"].to<JsonArray>();
  for (unsigned i = 0; i < 3; ++i) {
    const auto& port = saved.ports[i];
    if (port.unit == Unit::None) continue;
    const auto& window = windows[i];
    const bool flow = port.unit == Unit::Volume;
    auto row = entries.add<JsonObject>();
    row["output"] = founder::OUTPUTS[i].id;
    row["unit"] = flow ? "mL" : "Wh";
    row["rate_milli"] = port.rate;
    row["threshold_milli"] = port.threshold;
    row["saved_on_ms"] = port.onMs;
    row["saved_starts"] = port.starts;
    if (!sameLoad(i, port)) {
      row["state"] = "assignment_changed";
      continue;
    }
    CommandUsage total{port.onMs, port.starts};
    if (window.active && !addWindow(total, window.baseline, founderDigital::snapshot(i).usage, total)) {
      row["state"] = "counter_invalid";
      continue;
    }
    row["state"] = window.active ? "counting" : "saved";
    row["on_ms"] = total.onMs;
    row["starts"] = total.starts;
    row["estimated"] = double(total.onMs) / (flow ? 1000 : 3600000) * (double(port.rate) / 1000);
    row["threshold_reached"] = reached(total.onMs, port.rate, port.threshold, flow);
  }
}

Result change(Preferences& storage, JsonObjectConst request) {
  const bool start = text(request["action"], "start");
  const size_t fields = (start ? 10 : 7) + !request["cmd_id"].isUnbound() + !request["expires_at_s"].isUnbound();
  if (!ready || saved.revision == UINT32_MAX || request.size() != fields ||
      !request["confirm"].is<bool>() || !request["confirm"].as<bool>() ||
      !request["expected_revision"].is<uint32_t>() || request["expected_revision"] != saved.revision ||
      !request["expected_equipment_revision"].is<uint32_t>() ||
      request["expected_equipment_revision"] != founderEquipment::localRevision()) return Result::Invalid;
  unsigned index = 0;
  while (index < 3 && !text(request["output"], founder::OUTPUTS[index].id)) ++index;
  if (index == 3) return Result::Invalid;
  const auto sample = founderDigital::snapshot(index);
  if (sample.on) return Result::Invalid;
  auto next = saved;
  auto& port = next.ports[index];
  auto& window = windows[index];
  if (text(request["action"], "clear")) {
    if (port.unit == Unit::None) return Result::Invalid;
    port = {};
  } else if (!founderDigital::ready() || sample.usage.starts == UINT32_MAX) {
    return Result::Invalid;
  } else if (start) {
    if (port.unit != Unit::None || !request["rate_milli"].is<uint32_t>() ||
        !request["threshold_milli"].is<uint32_t>()) return Result::Invalid;
    port.unit = text(request["unit"], "mL") ? Unit::Volume : text(request["unit"], "Wh") ? Unit::Energy : Unit::None;
    port.rate = request["rate_milli"];
    port.threshold = request["threshold_milli"];
    port.equipment = founderEquipment::localRevision();
    if (port.unit == Unit::None || !port.rate || !port.threshold ||
        !founderEquipment::fixedRateLoad(index, port.unit == Unit::Volume) ||
        !founderEquipment::releaseFingerprint(port.fingerprint)) return Result::Invalid;
  } else {
    if (port.unit == Unit::None || !sameLoad(index, port)) return Result::Invalid;
    if (text(request["action"], "resume") && !window.active) {
      window = {true, sample.usage};
      return Result::Saved;
    }
    CommandUsage total{};
    if (!text(request["action"], "save") || !window.active ||
        !addWindow({port.onMs, port.starts}, window.baseline, sample.usage, total) ||
        (total.onMs == port.onMs && total.starts == port.starts)) return Result::Invalid;
    port.onMs = total.onMs;
    port.starts = total.starts;
  }
  next.schema = 1;
  ++next.revision;
  next.checksum = checksum(next);
  if (!founderStorage::saveFixed(storage, Key, next, ready)) return Result::Storage;
  window = {port.unit != Unit::None, sample.usage};
  saved = next;
  return Result::Saved;
}
}  // namespace founderUsage
