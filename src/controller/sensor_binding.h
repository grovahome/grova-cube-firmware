#pragma once

#include "controller/storage_checksum.h"
#include "controller/storage_readback.h"

namespace founderDevices {
// One record per physical SHT/SCD position. No writes on ordinary rediscovery.
class SensorBinding {
  struct Record {
    uint32_t version, position, low, high, checksum;
  };
  static_assert(sizeof(Record) == 20, "Sensor binding storage layout");
  enum class State { Unseen, Bound, Unreadable };
  State state = State::Unseen;
  uint64_t serial = 0;

  static uint32_t checksum(const Record& value) {
    return founderStorage::bytesChecksum(&value, offsetof(Record, checksum));
  }
  static bool write(Preferences& prefs, const char* key, unsigned position, uint64_t next) {
    Record record{1, position, uint32_t(next), uint32_t(next >> 32), 0};
    record.checksum = checksum(record);
    bool verified = false;
    return founderStorage::saveFixed(prefs, key, record, verified);
  }

 public:
  bool unseen() const { return state == State::Unseen; }
  bool readable() const { return state == State::Bound; }
  uint64_t accepted() const { return serial; }
  bool allows(uint64_t candidate) const { return readable() && serial == candidate; }

  // On first use, pin the observed identity. On an explicit replacement,
  // check the stored identity again before committing the new one.
  bool bind(unsigned position, uint64_t observed, bool replace = false) {
    if (position >= 27 || (replace ? !readable() || serial == observed : !unseen())) return false;
    const uint64_t previous = serial;
    state = State::Unreadable;
    const uint64_t limit = position % 3 == 2 ? 0xffffffffffffULL : 0xffffffffULL;
    if (observed > limit) return false;
    Preferences prefs;
    if (!prefs.begin("founder-app", false)) return false;
    char key[12];
    snprintf(key, sizeof(key), "sensor-%02u", position);
    const auto status = founderStorage::probeKey(prefs, key);
    if (status == founderStorage::KeyState::Present) {
      Record saved;
      if (prefs.getBytesLength(key) != sizeof(saved) ||
          prefs.getBytes(key, &saved, sizeof(saved)) != sizeof(saved) ||
          saved.version != 1 || saved.position != position || saved.checksum != checksum(saved)) return false;
      serial = uint64_t(saved.high) << 32 | saved.low;
      if (serial > limit || (replace && serial != previous)) return false;
    } else if (replace || status != founderStorage::KeyState::Missing) {
      return false;
    }
    if (replace || status == founderStorage::KeyState::Missing) {
      if (!write(prefs, key, position, observed)) return false;
      serial = observed;
    }
    state = State::Bound;
    return serial == observed;
  }
};
}  // namespace founderDevices
