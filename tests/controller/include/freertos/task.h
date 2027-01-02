#pragma once
#include "FreeRTOS.h"

inline unsigned fakeStackHighWaterMark = 4096;
inline unsigned fakeTaskCount = 12;
inline unsigned uxTaskGetNumberOfTasks() { return fakeTaskCount; }

inline unsigned uxTaskGetStackHighWaterMark(decltype(nullptr)) {
  return fakeStackHighWaterMark;
}

namespace testTasks {
inline bool defer = false, reject = false;
inline void (*pending)(void*) = nullptr;
inline unsigned starts = 0, deletes = 0;

inline void runPending() {
  const auto task = pending;
  pending = nullptr;
  task(nullptr);
}
}

inline int xTaskCreate(void (*task)(void*), const char*, unsigned, void* parameter, unsigned, void*) {
  if (testTasks::reject) return 0;
  ++testTasks::starts;
  if (testTasks::defer) testTasks::pending = task;
  else task(parameter);
  return pdPASS;
}

inline void vTaskDelete(decltype(nullptr)) {
  ++testTasks::deletes;
}
