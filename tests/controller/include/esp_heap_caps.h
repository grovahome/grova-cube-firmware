#pragma once
#include <cstdlib>
#include <limits>
#include <cassert>
enum { MALLOC_CAP_SPIRAM = 1, MALLOC_CAP_8BIT = 2, MALLOC_CAP_INTERNAL = 4 };
struct multi_heap_info_t {
  size_t total_free_bytes, largest_free_block, free_blocks;
};
inline void heap_caps_get_info(multi_heap_info_t* info, unsigned caps) {
  assert(caps == (MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT) || caps == (MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
  *info = caps & MALLOC_CAP_INTERNAL ? multi_heap_info_t{16000, 12000, 12} : multi_heap_info_t{90000, 50000, 4};
}
inline unsigned testExternalBlocks = 0, testExternalAttempts = 0;
inline size_t testExternalMaxBlock = std::numeric_limits<size_t>::max();
inline unsigned testExternalBlockLimit = std::numeric_limits<unsigned>::max();
inline void* heap_caps_malloc(size_t bytes, unsigned caps) {
  assert(caps == (MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
  ++testExternalAttempts;
  if (testExternalBlocks >= testExternalBlockLimit || bytes > testExternalMaxBlock) return nullptr;
  auto* block = std::malloc(bytes);
  if (block) ++testExternalBlocks;
  return block;
}
inline void heap_caps_free(void* block) {
  assert(block && testExternalBlocks);
  --testExternalBlocks;
  std::free(block);
}
