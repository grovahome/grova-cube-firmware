// OTA-001. Compile the pinned Update implementation with simulated flash.
#include <cassert>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <string>
#include <map>

namespace heap {
std::map<void*, size_t> live;
bool fail = false;
void* allocate(size_t n) {
  if (fail) return nullptr;
  auto p = std::malloc(n);
  assert(p && live.emplace(p, n).second);
  return p;
}
void release(void* p) {
  if (p) assert(live.erase(p) == 1);
  std::free(p);
}
}  // namespace heap

using String = std::string;
const String emptyString;
struct MD5Builder {
  void begin() {}
  void add(uint8_t*, size_t) {}
  void calculate() {}
  void getBytes(uint8_t*) {}
  String toString() { return "00000000000000000000000000000000"; }
};
struct Print { void println(const char*) {} };
struct Stream {
  int peek() { return -1; }
  size_t readBytes(uint8_t*, size_t) { return 0; }
};
constexpr int LOW = 0, OUTPUT = 1, ESP_IMAGE_HEADER_MAGIC = 0xe9;
void pinMode(int, int) {}
void digitalWrite(int, int) {}
void delay(int) {}
#define log_w(...)
#define log_d(...)
#define log_e(...)
#define SPI_FLASH_SEC_SIZE 4096
struct esp_partition_t {
  size_t address = 0x650000, size = 0x640000;
  bool encrypted = false;
} slot;
constexpr int ESP_PARTITION_TYPE_DATA = 1, ESP_PARTITION_SUBTYPE_DATA_SPIFFS = 2,
              ESP_PARTITION_SUBTYPE_DATA_FAT = 3;
const esp_partition_t* esp_ota_get_next_update_partition(const void*) { return &slot; }
const esp_partition_t* esp_partition_find_first(int, int, const char*) { return nullptr; }
struct SimulatedFlash {
  bool failWrite = false;
  bool allowRestore = false, restored = false, selected = false;
  uint8_t header[16]{};
  bool partitionRead(const esp_partition_t*, size_t offset, uint32_t* out, size_t count) {
    assert(restored && !offset && count == sizeof(header));
    memcpy(out, header, count);
    return true;
  }
  bool partitionEraseRange(const esp_partition_t*, size_t, size_t) { return true; }
  bool partitionWrite(const esp_partition_t*, size_t offset, uint32_t* data, size_t count) {
    if (offset < sizeof(header)) {
      assert(allowRestore && !restored && !offset && count == sizeof(header));
      memcpy(header, data, count);
      restored = true;
    }
    return !failWrite;
  }
} ESP;
int esp_ota_set_boot_partition(const esp_partition_t* partition) {
  assert(partition == &slot && ESP.restored && !ESP.selected);
  ESP.selected = true;
  return 0;
}

#include "tested_updater.inc"

static void checkHeader(const uint8_t* expected) {
#ifndef GROVA_TEST_STOCK_UPDATER
  if (expected) {
    assert(grovaOtaHeldHeader && !memcmp(grovaOtaHeldHeader, expected, ENCRYPTED_BLOCK_SIZE));
  } else {
    assert(!grovaOtaHeldHeader);
  }
#endif
}

int main() {
  uint8_t block[4096 + 1] = {ESP_IMAGE_HEADER_MAGIC, 2, 3, 4};
  for (unsigned i = 0; i < 16; ++i) {
    block[15] = i + 1;
    assert(Update.begin(8192));
    checkHeader(nullptr);
    assert(Update.write(block, 5) == 5);
    checkHeader(nullptr);
    assert(Update.write(block + 5, sizeof(block) - 5) == sizeof(block) - 5);
    assert(Update.progress() == 4096);
    checkHeader(block);
    Update.abort();
    assert(!Update.isRunning() && Update.getError() == UPDATE_ERROR_ABORT);
    checkHeader(nullptr);
  }
  size_t bytes = 0;
  for (const auto& item : heap::live) bytes += item.second;
  std::cout << "16 aborted transfers retained " << heap::live.size()
            << " allocations (" << bytes << " bytes)\n";
  if (!heap::live.empty()) return 1;

  heap::fail = true;
  assert(!Update.begin(8192) && !Update.isRunning() && heap::live.empty());
  checkHeader(nullptr);
  heap::fail = false;
  assert(Update.begin(8192));
  ESP.failWrite = true;
  assert(!Update.write(block, sizeof(block)) && Update.getError() == UPDATE_ERROR_WRITE);
  checkHeader(nullptr);
  assert(heap::live.empty());
  ESP.failWrite = false;
  assert(Update.begin(8192));
  assert(Update.write(block, sizeof(block)) == sizeof(block));
  assert(!Update.end() && Update.getError() == UPDATE_ERROR_ABORT && heap::live.empty());
  checkHeader(nullptr);
  assert(Update.begin(4096));
  assert(Update.setMD5("11111111111111111111111111111111"));
  assert(Update.write(block, 4096) == 4096);
  assert(!Update.end() && Update.getError() == UPDATE_ERROR_MD5 && heap::live.empty());
  checkHeader(nullptr);
  std::cout << "Allocation failure, flash failure, premature end and digest failure released all buffers\n";

  // Reuse the sector buffer with different bytes before restoring the header.
  uint8_t tail[4096] = {0x42};
  block[15] = 0x53;
  assert(Update.begin(8192));
  assert(Update.write(block, 4096) == 4096);
  assert(Update.write(tail, sizeof(tail)) == sizeof(tail));
  assert(Update.isFinished() && !ESP.restored && !ESP.selected);
  checkHeader(block);
  ESP.allowRestore = true;
  assert(Update.end() && ESP.selected && !memcmp(ESP.header, block, sizeof(ESP.header)));
  checkHeader(nullptr);
  assert(!Update.isRunning() && heap::live.empty());
  std::cout << "Retry restored the original header only at end and released all buffers\n";
}
