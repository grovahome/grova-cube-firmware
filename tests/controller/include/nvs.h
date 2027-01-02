#pragma once

#include <cassert>
#include <cstddef>

struct nvs_stats_t {
  size_t used_entries, free_entries, total_entries, namespace_count;
};
inline nvs_stats_t testBootStats{300, 330, 630, 12};
inline int testBootStatsError = 0;
inline unsigned testBootStatsCalls = 0;

inline int nvs_get_stats(const char* partition, nvs_stats_t* target) {
  assert(!partition && target);
  ++testBootStatsCalls;
  *target = testBootStats;
  return testBootStatsError;
}
