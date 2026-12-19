#pragma once

#include <cstdint>

struct esp_app_desc_t {
  uint8_t app_elf_sha256[32];
};

inline constexpr esp_app_desc_t fakeAppDescription{{
    0x00, 0x11, 0x22, 0x33, 0x44, 0x55, 0x66, 0x77,
    0x88, 0x99, 0xaa, 0xbb, 0xcc, 0xdd, 0xee, 0xff,
    0xf0, 0xe1, 0xd2, 0xc3, 0xb4, 0xa5, 0x96, 0x87,
    0x78, 0x69, 0x5a, 0x4b, 0x3c, 0x2d, 0x1e, 0x0f,
}};
inline constexpr char fakeElfSha256[] =
    "00112233445566778899aabbccddeefff0e1d2c3b4a5968778695a4b3c2d1e0f";
inline const esp_app_desc_t* appDescription = &fakeAppDescription;

inline const esp_app_desc_t* esp_ota_get_app_description() {
  return appDescription;
}

enum esp_partition_subtype_t {
  ESP_PARTITION_SUBTYPE_APP_FACTORY = 0x00,
  ESP_PARTITION_SUBTYPE_APP_OTA_0 = 0x10,
  ESP_PARTITION_SUBTYPE_APP_OTA_1 = 0x11,
};

constexpr unsigned ESP_PARTITION_TYPE_APP = 0;
struct esp_partition_t {
  esp_partition_subtype_t subtype;
  uint32_t address = 0x10000;
  uint32_t size = 0x640000;
  unsigned type = ESP_PARTITION_TYPE_APP;
  bool encrypted = false;
};

enum esp_ota_img_states_t : uint32_t {
  ESP_OTA_IMG_NEW = 0,
  ESP_OTA_IMG_PENDING_VERIFY = 1,
  ESP_OTA_IMG_VALID = 2,
  ESP_OTA_IMG_INVALID = 3,
  ESP_OTA_IMG_ABORTED = 4,
  ESP_OTA_IMG_UNDEFINED = 0xffffffff,
};

#ifndef ESP_OK
#define ESP_OK 0
#endif
inline constexpr int ESP_ERR_NOT_FOUND = 0x105;
inline constexpr int ESP_ERR_NOT_SUPPORTED = 0x106;
inline constexpr esp_partition_t fakeOta0{ESP_PARTITION_SUBTYPE_APP_OTA_0};
inline constexpr esp_partition_t fakeOta1{ESP_PARTITION_SUBTYPE_APP_OTA_1, 0x650000};
inline constexpr esp_partition_t fakeMisaligned{ESP_PARTITION_SUBTYPE_APP_OTA_1, 0x650004};
inline constexpr esp_partition_t fakeFactoryApp{ESP_PARTITION_SUBTYPE_APP_FACTORY};
inline const esp_partition_t* runningPartition = &fakeOta0;
inline esp_ota_img_states_t runningState = ESP_OTA_IMG_UNDEFINED;
inline int runningStateResult = ESP_ERR_NOT_FOUND;
inline int confirmResult = ESP_OK;
inline esp_ota_img_states_t confirmedState = ESP_OTA_IMG_VALID;
inline int confirmationReadResult = ESP_OK;
inline unsigned confirmCalls = 0;
inline unsigned imageChecks = 0;
inline int imageResult = ESP_OK;
inline uint8_t imageByte = 0x5a;
inline const esp_partition_t* otherPartition = nullptr;
inline const esp_partition_t* bootPartition = nullptr;
inline esp_ota_img_states_t otherState = ESP_OTA_IMG_UNDEFINED;
inline uint8_t otherImageByte = 0;
inline int otherImageResult = ESP_OK;
inline uint8_t slotCount = 2;
inline bool canRollback = true, failRollback = false;
inline unsigned rollbackCalls = 0;
struct SimulatedRollback {};

inline const esp_partition_t* esp_ota_get_boot_partition() { return bootPartition; }
inline const esp_partition_t* esp_ota_get_next_update_partition(const esp_partition_t*) { return otherPartition; }
inline uint8_t esp_ota_get_app_partition_count() { return slotCount; }
inline bool esp_ota_check_rollback_is_possible() { return canRollback; }
inline int esp_ota_mark_app_invalid_rollback_and_reboot() {
  ++rollbackCalls;
  if (failRollback) return ESP_ERR_NOT_SUPPORTED;
  throw SimulatedRollback{};
}

inline int esp_partition_get_sha256(const esp_partition_t* partition, uint8_t* digest) {
  if (partition && partition == otherPartition) {
    if (otherImageResult != ESP_OK) return otherImageResult;
    for (unsigned i = 0; i < 32; ++i) digest[i] = otherImageByte;
    return ESP_OK;
  }
  ++imageChecks;
  if (!partition || partition != runningPartition) return ESP_ERR_NOT_SUPPORTED;
  for (unsigned i = 0; i < 32; ++i) digest[i] = imageByte;
  return imageResult;
}

inline const esp_partition_t* esp_ota_get_running_partition() {
  return runningPartition;
}

inline int esp_ota_get_state_partition(const esp_partition_t* partition, esp_ota_img_states_t* state) {
  if (partition && partition == otherPartition) {
    *state = otherState;
    return ESP_OK;
  }
  if (partition != runningPartition) return ESP_ERR_NOT_SUPPORTED;
  if (runningStateResult == ESP_OK) *state = runningState;
  return runningStateResult;
}

inline int esp_ota_mark_app_valid_cancel_rollback() {
  ++confirmCalls;
  if (confirmResult == ESP_OK) {
    runningState = confirmedState;
    runningStateResult = confirmationReadResult;
  }
  return confirmResult;
}
