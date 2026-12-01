#pragma once

inline unsigned fakeStackHighWaterMark = 4096;

inline unsigned uxTaskGetStackHighWaterMark(decltype(nullptr)) {
  return fakeStackHighWaterMark;
}
