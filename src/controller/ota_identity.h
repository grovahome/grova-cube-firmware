#pragma once
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include "controller/ota_channel.h"

// NUL-terminated compatibility tag immediately after the terminated
// version in the first segment. It is covered by the application digest.
#define GROVA_PLAN_LEDGER_TAG "GROVA-PLAN:3"

namespace founderOta {
// Pinned S3 application layout, shared with tools/firmware_image.py.
// Update keeps bytes 0..15 out of flash until end(). The SDK checks the
// image header, silicon compatibility and checksum during activation.
constexpr size_t MaxBytes = 0x640000;
constexpr size_t DescriptorStart = 32;
constexpr size_t DescriptorEnd = DescriptorStart + 256;
constexpr size_t DigestBytes = 32;

inline bool plausibleSize(size_t bytes) {
  return bytes > DescriptorEnd + DigestBytes && bytes <= MaxBytes;
}

template<class Read>
bool stagedIdentity(size_t bytes, Read read, char (&label)[32], bool requirePlanV3 = false) {
  if (!plausibleSize(bytes)) return false;
  uint8_t block[512];
  if (!read(16, block, DescriptorEnd - 16)) return false;
  // Hash appended, valid first segment size and SDK application descriptor.
  const uint32_t first = uint32_t(block[12]) | uint32_t(block[13]) << 8 |
                         uint32_t(block[14]) << 16 | uint32_t(block[15]) << 24;
  if (block[7] != 1 || first % 4 || first < 256 || first >= bytes - DescriptorStart - DigestBytes ||
      memcmp(block + 16, "\x32\x54\xcd\xab", 4)) return false;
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
            uint8_t capability[sizeof(GROVA_PLAN_LEDGER_TAG)];
            const size_t next = offset + i + 1;
            if (end - next < sizeof(capability) || !read(next, capability, sizeof(capability)) ||
                memcmp(capability, GROVA_PLAN_LEDGER_TAG, sizeof(capability))) return false;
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

// For a reinstall, require the same appended image fingerprint as the
// verified running partition. The SDK still validates the actual image.
template<class Read>
bool stagedRelease(size_t bytes, Read read, const ChannelSelection& choice,
                   const char* current, const char* runningDigest, bool requirePlanV3 = false) {
  char label[32];
  if (!stagedIdentity(bytes, read, label, requirePlanV3) || !choice.accepts(current, label)) return false;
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
  return present != 0;
}
}  // namespace founderOta
