#pragma once

#include <stddef.h>
#include <string.h>
#include "controller/ota_identity.h"
#include "controller/ota_partition.h"
#include "controller/storage_checksum.h"

namespace founderOta {
// A compatible predecessor issues this only after Update.end() selected
// the new slot. Change the format before any incompatible storage migration.
// It is a one-boot continuity check, not a signature or persistent authority.
struct RecoveryPair {
  uint32_t format, previousAddress, previousSize, candidateAddress, candidateSize;
  char previous[65], candidate[65], publisher[66];
  uint32_t checksum;
};
static_assert(sizeof(RecoveryPair) == 220, "Review the retained OTA record layout");
constexpr uint32_t Staged = 0x47525301, Returning = 0x47525201;
#ifdef GROVA_SIGNED_OTA
constexpr char RecoveryPublisher[] = GROVA_OTA_KEY_HEX;
#else
constexpr char RecoveryPublisher[] = "";
#endif

inline uint32_t pairChecksum(const RecoveryPair& pair) {
  return founderStorage::bytesChecksum(&pair, offsetof(RecoveryPair, checksum));
}

inline bool slotState(const esp_partition_t* slot, esp_ota_img_states_t expected) {
  esp_ota_img_states_t state;
  return esp_ota_get_state_partition(slot, &state) == ESP_OK && state == expected;
}

inline bool selectedSlot(const esp_partition_t* slot) {
  const auto* boot = esp_ota_get_boot_partition();
  return esp_ota_get_app_partition_count() == 2 && validSlot(boot) &&
         boot->address == slot->address && boot->size == slot->size && boot->subtype == slot->subtype;
}

inline bool matchesSlots(const RecoveryPair& pair, const esp_partition_t* previous,
                         const esp_partition_t* candidate) {
  return separateSlots(previous, candidate) && previous->address == pair.previousAddress &&
         previous->size == pair.previousSize && candidate->address == pair.candidateAddress &&
         candidate->size == pair.candidateSize;
}

// RTC memory can be lost or move between images. Copy untrusted bytes
// into ordinary memory, consume them once, and reject any other layout.
struct RetainedRecovery {
  volatile uint8_t data[sizeof(RecoveryPair)];

  void clear() {
    for (auto& byte : data) byte = 0;
  }
  void save(RecoveryPair& pair, uint32_t format) {
    pair.format = format;
    pair.checksum = pairChecksum(pair);
    const auto* bytes = reinterpret_cast<const uint8_t*>(&pair);
    for (size_t i = 0; i < sizeof(data); ++i) data[i] = bytes[i];
  }
  bool take(RecoveryPair& pair, const char* reason) {
    auto* bytes = reinterpret_cast<uint8_t*>(&pair);
    for (size_t i = 0; i < sizeof(data); ++i) bytes[i] = data[i];
    clear();
    return reason && !strcmp(reason, "SOFTWARE") &&
           (pair.format == Staged || pair.format == Returning) && pair.checksum == pairChecksum(pair) &&
           !memcmp(pair.publisher, RecoveryPublisher, sizeof(RecoveryPublisher));
  }
};
}  // namespace founderOta
