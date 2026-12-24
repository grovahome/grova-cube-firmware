#pragma once
#include <cstddef>
#include <cstring>
#include <cassert>
#include <esp_timer.h>

// The ROM is linked in device builds. The host fixture exercises framing,
// bounded iterations and fallback using an embedded NUL in its output.
#if defined(GROVA_PAIRED_ACCESS) && defined(__linux__)
#include <zlib.h>
inline bool testZlibStatus = false;
struct tdefl_compressor { const Bytef* start; size_t size; };
#else
struct tdefl_compressor {};
#endif
enum tdefl_flush { TDEFL_NO_FLUSH, TDEFL_FINISH };
enum { TDEFL_WRITE_ZLIB_HEADER = 4096, TDEFL_GREEDY_PARSING_FLAG = 16384,
       TDEFL_STATUS_OKAY = 0, TDEFL_STATUS_DONE = 1 };
inline bool testDeflateStalled = false;
inline unsigned testEncoderChunkUs = 0;
inline int tdefl_init(tdefl_compressor* encoder, void*, void*, int flags) {
  assert(flags & TDEFL_WRITE_ZLIB_HEADER);
  *encoder = {};
  return TDEFL_STATUS_OKAY;
}
inline int tdefl_compress(tdefl_compressor* encoder, const void* bytes, size_t* input, void* data,
                          size_t* output, tdefl_flush flush) {
#if defined(GROVA_PAIRED_ACCESS) && defined(__linux__)
  // The status encoder passes consecutive slices of one immutable String.
  // Give Chromium a real zlib stream within the firmware's wire budget.
  if (testZlibStatus) {
    if (!encoder->size) encoder->start = static_cast<const Bytef*>(bytes);
    assert(encoder->start + encoder->size == bytes);
    encoder->size += *input;
    uLongf capacity = *output;
    *output = 0;
    if (flush != TDEFL_FINISH) return TDEFL_STATUS_OKAY;
    if (compress2(static_cast<Bytef*>(data), &capacity, encoder->start, encoder->size, Z_DEFAULT_COMPRESSION) != Z_OK)
      return -1;
    *output = capacity;
    return TDEFL_STATUS_DONE;
  }
#else
  (void)encoder;
  (void)bytes;
#endif
  simulatedTimerOffsetUs += testEncoderChunkUs;
  assert(*input <= 1024 && *output >= 3);
  if (testDeflateStalled) *input = 0;
  *output = 0;
  if (flush != TDEFL_FINISH || testDeflateStalled) return TDEFL_STATUS_OKAY;
  std::memcpy(data, "a\0b", 3);
  *output = 3;
  return TDEFL_STATUS_DONE;
}
