#pragma once
#include <esp_ota_ops.h>

namespace founderOta {
// Same application ranges as the unsigned Founder first-flash verifier.
// A smaller slot remains usable if it holds the announced application.
inline bool validSlot(const esp_partition_t* slot) {
  constexpr uint32_t FlashBytes = 16 * 1024 * 1024;
  if (!slot || slot->type != ESP_PARTITION_TYPE_APP || slot->encrypted ||
      !slot->size || slot->size % 0x1000 || slot->address >= FlashBytes ||
      slot->size > FlashBytes - slot->address) return false;
  if (slot->subtype == ESP_PARTITION_SUBTYPE_APP_OTA_0) return slot->address == 0x10000;
  return slot->subtype == ESP_PARTITION_SUBTYPE_APP_OTA_1 &&
         slot->address > 0x10000 && slot->address % 0x10000 == 0;
}

inline bool separateSlots(const esp_partition_t* running, const esp_partition_t* target) {
  if (!validSlot(running) || !validSlot(target) || running->subtype == target->subtype) return false;
  return running->address + running->size <= target->address ||
         target->address + target->size <= running->address;
}
}  // namespace founderOta
