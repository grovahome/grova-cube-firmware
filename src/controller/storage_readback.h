#pragma once

#include <Preferences.h>
#include <string.h>

namespace founderStorage {
// Only for small fixed-size records. A rejected write leaves the old
// readiness unchanged. An acknowledged but unverified write invalidates it.
template <typename T>
bool saveFixed(Preferences& storage, const char* key, const T& record, bool& valid) {
  static_assert(sizeof(T) <= 128, "Use a bounded heap buffer for larger settings");
  if (storage.putBytes(key, &record, sizeof(T)) != sizeof(T)) return false;
  uint8_t saved[sizeof(T)];
  valid = storage.getBytesLength(key) == sizeof(T) &&
          storage.getBytes(key, saved, sizeof(saved)) == sizeof(saved) &&
          memcmp(saved, &record, sizeof(T)) == 0;
  return valid;
}
}  // namespace founderStorage
