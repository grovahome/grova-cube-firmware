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

inline StorageWrite writeWithBuffer(Preferences& storage, const char* key, const void* bytes,
                                    size_t size, uint8_t* saved) {
  const bool acknowledged = storage.putBytes(key, bytes, size) == size;
  const size_t length = storage.getBytesLength(key);
  const bool sameSize = length == size;
  const bool readable = sameSize && storage.getBytes(key, saved, size) == size;
  const bool matches = readable && memcmp(saved, bytes, size) == 0;
  // A commit error can leave the requested bytes visible. Do not authorize
  // the old RAM configuration or claim the new one was durably saved.
  if (acknowledged) return matches ? StorageWrite::Confirmed : StorageWrite::Unverified;
  if (!length && probeKey(storage, key) != KeyState::Missing) return StorageWrite::Unverified;
  if (!sameSize || (readable && !matches)) return StorageWrite::NotSaved;
  return StorageWrite::Unverified;
}

// The caller bounds size before serialization. Allocate before changing NVS.
inline StorageWrite writeVerified(Preferences& storage, const char* key, const void* bytes, size_t size,
                                  bool sensitive = false) {
  std::unique_ptr<uint8_t[]> saved(new (std::nothrow) uint8_t[size]);
  if (!saved) return StorageWrite::NotSaved;
  const auto result = writeWithBuffer(storage, key, bytes, size, saved.get());
  if (sensitive) {
    volatile uint8_t* buffer = saved.get();
    for (size_t i = 0; i < size; ++i) buffer[i] = 0;
  }
  return result;
}

// Small fixed records use the same verification with a bounded stack buffer.
// Keep prior readiness on a rejected write and invalidate it on uncertainty.
template <typename T>
bool saveFixed(Preferences& storage, const char* key, const T& record, bool& valid) {
  static_assert(sizeof(T) <= 128, "Use a bounded heap buffer for larger settings");
  uint8_t saved[sizeof(T)];
  const auto result = writeWithBuffer(storage, key, &record, sizeof(T), saved);
  if (result == StorageWrite::NotSaved) return false;
  valid = result == StorageWrite::Confirmed;
  return valid;
}
}  // namespace founderStorage
