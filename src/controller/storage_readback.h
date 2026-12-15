#pragma once

#include <Preferences.h>
#include <memory>
#include <new>
#include <string.h>

namespace founderStorage {
enum class KeyState { Present, Missing, Inconsistent };

// A transient lookup failure must not replace saved settings with defaults.
// Confirm absence only on a miss. A disagreement requires recovery.
inline KeyState probeKey(Preferences& storage, const char* key) {
  if (storage.isKey(key)) return KeyState::Present;
  return storage.isKey(key) ? KeyState::Inconsistent : KeyState::Missing;
}

enum class StorageWrite { NotSaved, Unverified, Confirmed };

// The caller bounds size before serialization. Allocate before changing NVS.
inline StorageWrite writeVerified(Preferences& storage, const char* key, const void* bytes, size_t size,
                                  bool sensitive = false) {
  std::unique_ptr<uint8_t[]> saved(new (std::nothrow) uint8_t[size]);
  if (!saved) return StorageWrite::NotSaved;
  const bool acknowledged = storage.putBytes(key, bytes, size) == size;
  const size_t length = storage.getBytesLength(key);
  const bool sameSize = length == size;
  const bool readable = sameSize && storage.getBytes(key, saved.get(), size) == size;
  const bool matches = readable && memcmp(saved.get(), bytes, size) == 0;
  if (sensitive) {
    volatile uint8_t* buffer = saved.get();
    for (size_t i = 0; i < size; ++i) buffer[i] = 0;
  }
  // A commit error can leave the requested bytes visible. Do not authorize
  // the old RAM configuration or claim the new one was durably saved.
  if (acknowledged) return matches ? StorageWrite::Confirmed : StorageWrite::Unverified;
  if (!length && probeKey(storage, key) != KeyState::Missing) return StorageWrite::Unverified;
  if (!sameSize || (readable && !matches)) return StorageWrite::NotSaved;
  return StorageWrite::Unverified;
}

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
