#pragma once
#include <cstdlib>
#include <cassert>
enum { MALLOC_CAP_SPIRAM = 1, MALLOC_CAP_8BIT = 2 };
inline unsigned testExternalBlocks = 0;
inline unsigned testExternalBlockLimit = 2;
inline void* heap_caps_malloc(size_t bytes, unsigned caps) {
  assert(caps == (MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
  if (testExternalBlocks >= testExternalBlockLimit) return nullptr;
  auto* block = std::malloc(bytes);
  if (block) ++testExternalBlocks;
  return block;
}
inline void heap_caps_free(void* block) {
  assert(block && testExternalBlocks);
  --testExternalBlocks;
  std::free(block);
}
