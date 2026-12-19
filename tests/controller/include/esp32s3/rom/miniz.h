#pragma once
#include <cstddef>
#include <cstring>
#include <cassert>
#include <esp_timer.h>

// The ROM is linked in device builds. The host fixture exercises framing,
// bounded iterations and fallback using an embedded NUL in its output.
struct tdefl_compressor {};
enum tdefl_flush { TDEFL_NO_FLUSH, TDEFL_FINISH };
enum { TDEFL_WRITE_ZLIB_HEADER = 4096, TDEFL_GREEDY_PARSING_FLAG = 16384,
       TDEFL_STATUS_OKAY = 0, TDEFL_STATUS_DONE = 1 };
inline bool testDeflateStalled = false;
inline unsigned testEncoderChunkUs = 0;
inline int tdefl_init(tdefl_compressor*, void*, void*, int flags) {
  assert(flags & TDEFL_WRITE_ZLIB_HEADER);
  return TDEFL_STATUS_OKAY;
}
inline int tdefl_compress(tdefl_compressor*, const void*, size_t* input, void* data,
                          size_t* output, tdefl_flush flush) {
  simulatedTimerOffsetUs += testEncoderChunkUs;
  assert(*input <= 1024 && *output >= 3);
  if (testDeflateStalled) *input = 0;
  *output = 0;
  if (flush != TDEFL_FINISH || testDeflateStalled) return TDEFL_STATUS_OKAY;
  std::memcpy(data, "a\0b", 3);
  *output = 3;
  return TDEFL_STATUS_DONE;
}
