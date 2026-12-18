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
#ifdef GROVA_SIGNED_OTA
using UpdateClass = FakeUpdater;
constexpr int ENCRYPTED_BLOCK_SIZE = 16;
#endif
