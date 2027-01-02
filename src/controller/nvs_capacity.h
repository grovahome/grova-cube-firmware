#pragma once

#include <nvs.h>

namespace founderStorage {
inline nvs_stats_t inspectNvs() {
  nvs_stats_t stats{};
  if (nvs_get_stats(nullptr, &stats) != 0 || !stats.total_entries ||
      stats.used_entries > stats.total_entries ||
      stats.free_entries > stats.total_entries - stats.used_entries ||
      stats.namespace_count > stats.used_entries) return {};
  return stats;
}

// ESP-IDF 4.4 blob index, at least one chunk header and 32 bytes per
// entry. Further chunks, page boundaries and collection need more.
constexpr size_t minimumBlobEntries(size_t bytes) {
  return 2 + bytes / 32 + (bytes % 32 != 0);
}

inline bool hasMinimumSpace(size_t bytes) {
  return bytes && inspectNvs().free_entries >= minimumBlobEntries(bytes);
}

struct RestoreSize {
  size_t recordBytes = 0;
  size_t initialBudgetEntries = 0;
  size_t minimumEntries() const { return minimumBlobEntries(recordBytes) + initialBudgetEntries; }
  bool fits() const { return recordBytes && inspectNvs().free_entries >= minimumEntries(); }
};
}  // namespace founderStorage
