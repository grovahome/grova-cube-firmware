#pragma once
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <cassert>
#include <esp_timer.h>

enum { TINFL_STATUS_DONE = 0, TINFL_STATUS_HAS_MORE_OUTPUT = 2, TINFL_STATUS_FAILED = -1 };
inline bool testDecodeFailure = false;
inline unsigned testDecodeCalls = 0;
#ifdef GROVA_TEST_INFLATE
#include <zlib.h>
struct tinfl_decompressor {
  z_stream z{};
  ~tinfl_decompressor() { inflateEnd(&z); }
};
inline void tinfl_init(tinfl_decompressor* dec) {
  assert(inflateInit2(&dec->z, -14) == Z_OK);
}
#else
struct tinfl_decompressor { size_t offset = 0; };
inline void tinfl_init(tinfl_decompressor*) {}
#endif
inline int tinfl_decompress(tinfl_decompressor* dec, const uint8_t* data, size_t* input,
                            uint8_t* start, uint8_t* dest, size_t* output, unsigned flags) {
  assert(start == dest && *output == 16384 && flags == 0);
  ++testDecodeCalls;
  if (testDecodeFailure) return TINFL_STATUS_FAILED;
#ifdef GROVA_TEST_INFLATE
  auto& z = dec->z;
  z.next_in = const_cast<uint8_t*>(data);
  z.avail_in = *input;
  z.next_out = dest;
  z.avail_out = *output;
  int status = inflate(&z, Z_NO_FLUSH);
  *input -= z.avail_in;
  *output -= z.avail_out;
  if (status == Z_STREAM_END) return TINFL_STATUS_DONE;
  return status == Z_OK ? TINFL_STATUS_HAS_MORE_OUTPUT : TINFL_STATUS_FAILED;
#else
  (void)data;
  static const char fixture[] =
#include "dashboard_fixture.inc"
  ;
  const size_t left = sizeof(fixture) - 1 - dec->offset;
  if (*output > left) *output = left;
  std::memcpy(dest, fixture + dec->offset, *output);
  dec->offset += *output;
  *input = 0;
  return left == *output ? TINFL_STATUS_DONE : TINFL_STATUS_HAS_MORE_OUTPUT;
#endif
}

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
