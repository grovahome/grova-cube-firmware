#pragma once
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include "controller/ota_channel.h"

// NUL-terminated compatibility tag immediately after the terminated
// version in the first segment. It is covered by the application digest.
#define GROVA_PLAN_LEDGER_TAG "GROVA-PLAN:3"
#ifdef GROVA_SIGNED_OTA
#include "ota_publisher.h"
#define GROVA_OTA_CAPABILITIES GROVA_PLAN_LEDGER_TAG "\0GROVA-OTA:1:" GROVA_OTA_KEY_HEX
#else
#define GROVA_OTA_CAPABILITIES GROVA_PLAN_LEDGER_TAG
#endif

namespace founderOta {
// Pinned S3 application layout, shared with tools/firmware_image.py.
// Update keeps bytes 0..15 in RAM until end(). Check the target, segment
// count and entry point before the SDK restores the header for activation.
constexpr size_t HeldBytes = 16;
constexpr uint16_t S3ChipId = 9;
constexpr size_t MaxBytes = 0x640000;
constexpr size_t DescriptorStart = 32;
constexpr size_t DescriptorEnd = DescriptorStart + 256;
constexpr size_t DigestBytes = 32;

inline bool plausibleSize(size_t bytes) {
  return bytes > DescriptorEnd + DigestBytes && bytes <= MaxBytes;
}

inline uint32_t little32(const uint8_t* p) {
  return uint32_t(p[0]) | uint32_t(p[1]) << 8 | uint32_t(p[2]) << 16 | uint32_t(p[3]) << 24;
}

struct LoadRange {
  uint32_t start, end;

  bool within(uint32_t low, uint32_t high) const { return start >= low && end <= high; }
  bool overlaps(LoadRange other) const { return start < other.end && other.start < end; }
  bool mapped() const {
    return within(0x3c000000, 0x3e000000) || within(0x42000000, 0x44000000);
  }
  bool executable() const {
    return within(0x40370000, 0x403e0000) || within(0x42000000, 0x44000000) ||
           within(0x600fe000, 0x60100000);
  }
  bool valid(size_t offset) const {
    if (end <= start) return false;
    if (mapped()) return uint16_t(start) == uint16_t(offset);
    return executable() || within(0x3fc88000, 0x3fd00000) || within(0x50000000, 0x50002000);
  }
  bool aliases(LoadRange other) const {
    // The upper S3 IRAM window and the start of DRAM share the same bytes.
    if (end <= 0x40378000 || end > 0x403e0000) return false;
    constexpr uint32_t offset = 0x40378000 - 0x3fc88000;
    return other.overlaps({(start < 0x40378000 ? 0x40378000 : start) - offset, end - offset});
  }
  bool conflicts(LoadRange other) const {
    if (overlaps(other) || aliases(other) || other.aliases(*this)) return true;
    return mapped() && other.mapped() && (start >> 16) <= ((other.end - 1) >> 16) &&
           (other.start >> 16) <= ((end - 1) >> 16);
  }
};

// Follow the declared count, including zero-address alignment segments.
template<class Read>
bool stagedLayout(size_t bytes, const uint8_t* header, Read read, uint32_t firstAddress, uint32_t firstLength) {
  if (!plausibleSize(bytes) || bytes % 16 || !firstAddress || firstLength < 256) return false;
  if (!header || header[0] != 0xe9 || !header[1] || header[1] > 16 ||
      (uint16_t(header[12]) | uint16_t(header[13]) << 8) != S3ChipId) return false;
  const uint32_t entry = little32(header + 4);
  LoadRange ranges[16];
  unsigned loaded = 0;
  bool entryLoaded = false;
  const size_t footer = bytes - DigestBytes;
  size_t offset = DescriptorStart;
  uint32_t address = firstAddress, length = firstLength;
  uint8_t block[128];
  for (unsigned segment = 0; segment < header[1]; ++segment) {
    if (length % 4 || length >= footer - offset) return false;
    if (address && length) {
      LoadRange range{address, uint32_t(address + length)};
      if (!range.valid(offset)) return false;
      for (unsigned i = 0; i < loaded; ++i) if (range.conflicts(ranges[i])) return false;
      ranges[loaded++] = range;
      if (range.executable() && entry >= range.start && entry < range.end) entryLoaded = true;
    } else if (!address) {
      for (size_t n = 0; n < length;) {
        const size_t count = length - n < sizeof(block) ? length - n : sizeof(block);
        if (!read(offset + n, block, count)) return false;
        for (size_t i = 0; i < count; ++i) if (block[i]) return false;
        n += count;
      }
    }
    offset += length;
    const size_t remaining = footer - offset;
    if (segment + 1 == header[1]) {
      if (!entryLoaded || remaining > 16 || !read(offset, block, remaining)) return false;
      for (size_t i = 0; i + 1 < remaining; ++i) if (block[i]) return false;
      if (!read(footer, block, DigestBytes)) return false;
      uint8_t digest = 0;
      for (size_t i = 0; i < DigestBytes; ++i) digest |= block[i];
      return digest != 0;
    }
    if (remaining <= 8 || !read(offset, block, 8)) return false;
    address = little32(block);
    length = little32(block + 4);
    offset += 8;
  }
  return false;
}

template<class Read>
bool stagedIdentity(size_t bytes, const uint8_t* header, Read read, char (&label)[32], bool requirePlanV3 = false) {
#ifdef GROVA_SIGNED_OTA
  // An authorized update must retain both the ledger reader and the same publisher.
  requirePlanV3 = true;
#endif
  if (!plausibleSize(bytes)) return false;
  uint8_t block[512];
  if (!read(HeldBytes, block, DescriptorEnd - HeldBytes)) return false;
  const uint32_t first = little32(block + 12);
  if (block[7] != 1 || memcmp(block + 16, "\x32\x54\xcd\xab", 4) ||
      !stagedLayout(bytes, header, read, little32(block + 8), first)) return false;
  uint8_t elf = 0;
  for (unsigned i = 0; i < DigestBytes; ++i) elf |= block[16 + 144 + i];
  if (!elf) return false;

  // Keep the record separator separate. A second complete prefix in this
  // code would itself invalidate the compiled firmware's version record.
  constexpr char tag[] = "GROVA-FOUNDER-S3:";
  const size_t end = DescriptorStart + first;
  size_t matched = 0, length = 0;
  bool version = false, found = false;
  for (size_t offset = DescriptorEnd; offset < end;) {
    const size_t count = end - offset < sizeof(block) ? end - offset : sizeof(block);
    if (!read(offset, block, count)) return false;
    for (size_t i = 0; i < count; ++i) {
      const uint8_t c = block[i];
      if (version) {
        if (!c) {
          if (!length) return false;
          if (requirePlanV3) {
            uint8_t capability[sizeof(GROVA_OTA_CAPABILITIES)];
            const size_t next = offset + i + 1;
            if (end - next < sizeof(capability) || !read(next, capability, sizeof(capability)) ||
                memcmp(capability, GROVA_OTA_CAPABILITIES, sizeof(capability))) return false;
          }
          found = true;
          version = false;
          continue;
        }
        const bool alnum = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9');
        if (!alnum && (!length || (c != '_' && c != '.' && c != '-'))) return false;
        if (length >= sizeof(label) - 1) return false;
        label[length++] = static_cast<char>(c);
      } else if (c == 0x1e) {
        matched = 1;
      } else if (matched && c == tag[matched - 1]) {
        if (++matched == sizeof(tag)) {
          if (found) return false;
          version = true;
          matched = 0;
        }
      } else {
        matched = 0;
      }
    }
    offset += count;
  }
  label[length] = 0;
  return found;
}

// Compare the withheld bytes and independently determine the installed
// length from the running header, never from the unused slot remainder.
template<class ReadInstalled>
bool installedLengthMatches(size_t bytes, const uint8_t* candidate, ReadInstalled installed) {
  uint8_t header[24];
  if (!plausibleSize(bytes) || !candidate || !installed(0, header, sizeof(header)) ||
      memcmp(candidate, header, HeldBytes) ||
      header[0] != 0xe9 || !header[1] || header[1] > 16 || header[23] != 1) return false;
  size_t cursor = sizeof(header);
  const size_t footer = bytes - DigestBytes;
  for (unsigned segment = 0; segment < header[1]; ++segment) {
    uint8_t data[8];
    if (footer - cursor <= sizeof(data) || !installed(cursor, data, sizeof(data))) return false;
    cursor += sizeof(data);
    const uint32_t length = little32(data + 4);
    if (length % 4 || length >= footer - cursor) return false;
    cursor += length;
  }
  // The segment checksum is the last byte of its 16-byte block.
  return (cursor | size_t(15)) + 1 == footer;
}

template<class Read, class ReadInstalled>
bool stagedRelease(size_t bytes, const uint8_t* header, Read read, ReadInstalled installed, const ChannelSelection& choice,
                   const char* current, const char* runningDigest, bool requirePlanV3 = false) {
  char label[32];
  if (!stagedIdentity(bytes, header, read, label, requirePlanV3) || !choice.accepts(current, label)) return false;
  if (strcmp(label, current)) return true;
  uint8_t trailer[DigestBytes];
  if (!runningDigest || strlen(runningDigest) != 2 * DigestBytes ||
      !read(bytes - DigestBytes, trailer, DigestBytes)) return false;
  constexpr char hex[] = "0123456789abcdef";
  uint8_t present = 0;
  for (size_t i = 0; i < DigestBytes; ++i) {
    present |= trailer[i];
    if (runningDigest[2 * i] != hex[trailer[i] >> 4] || runningDigest[2 * i + 1] != hex[trailer[i] & 15]) return false;
  }
  if (!present || !installedLengthMatches(bytes, header, installed)) return false;
  // Compare the remaining bytes, including padding and digest.
  uint8_t original[256], candidate[256];
  for (size_t offset = HeldBytes; offset < bytes;) {
    const size_t count = bytes - offset < sizeof(original) ? bytes - offset : sizeof(original);
    if (!installed(offset, original, count) || !read(offset, candidate, count) ||
        memcmp(original, candidate, count)) return false;
    offset += count;
  }
  return true;
}
}  // namespace founderOta
