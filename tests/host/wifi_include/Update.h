#pragma once

constexpr int U_FLASH = 0;
constexpr int U_SPIFFS = 100;
struct FakeUpdater {
  unsigned aborts = 0;
  void abort() { ++aborts; }
};
inline FakeUpdater Update;
