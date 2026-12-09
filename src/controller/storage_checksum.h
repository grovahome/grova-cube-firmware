#pragma once

#include <stddef.h>
#include <stdint.h>

namespace founderStorage {
inline uint32_t bytesChecksum(const void* ptr, size_t length) {
  uint32_t h = 2166136261UL;
  const auto* b = static_cast<const uint8_t*>(ptr);
  for (size_t n = 0; n < length; ++n) {
    h = (h ^ b[n]) * 16777619UL;
  }
  return h;
}
}  // namespace founderStorage
