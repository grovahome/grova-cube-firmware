#pragma once

constexpr int U_FLASH = 0;
constexpr int U_SPIFFS = 100;
struct FakeUpdater {
  unsigned aborts = 0, announced = 20000;
  bool complete = true;
  unsigned size() const { return announced; }
  bool isFinished() const { return complete; }
  void abort() { ++aborts; }
};
inline FakeUpdater Update;
constexpr int ENCRYPTED_BLOCK_SIZE = 16;
inline const uint8_t fakeHeader[ENCRYPTED_BLOCK_SIZE]{};
inline const uint8_t* grovaOtaHeldHeader = fakeHeader;
