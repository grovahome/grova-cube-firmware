#include <cassert>
#include <cstdint>
#include <cstring>
#include <iostream>

#include "controller/clock.h"
#include "controller/rtc.h"
#include "modules/time_sync.h"

#include <esp_sntp.h>

static constexpr uint32_t RtcTime = 1796284800;
static constexpr uint32_t NtpTime = RtcTime + 90;
static unsigned long uptimeMs = 0;
static time_t wallClock = 0;
static unsigned rtcReads = 0, rtcWrites = 0;
static uint32_t lastRtcWrite = 0;
static bool rtcReadable = false;
static void (*onSync)(timeval*) = nullptr;

unsigned long millis() { return uptimeMs; }
time_t testClockTime(time_t*) { return wallClock; }
int testClockSetTime(const timeval* value, const void*) {
  wallClock = value->tv_sec;
  return 0;
}
int testClockSetEnv(const char*, const char*, int) { return 0; }
void testClockApplyTimezone() {}
tm* testClockLocaltime(const time_t*, tm* output) { return output; }
void configTzTime(const char*, const char*) {}
void sntp_set_time_sync_notification_cb(void (*callback)(timeval*)) { onSync = callback; }

namespace founderRtc {
bool begin() { return true; }
bool present() { return true; }
bool backupConfigured() { return true; }
bool read(uint32_t& stamp) {
  ++rtcReads;
  if (!rtcReadable) return false;
  stamp = RtcTime;
  return true;
}
bool write(uint32_t stamp) {
  ++rtcWrites;
  lastRtcWrite = stamp;
  return true;
}
}  // namespace founderRtc

static void notifySync(uint32_t stamp) {
  timeval event{};
  event.tv_sec = stamp;
  assert(onSync);
  onSync(&event);
}

int main() {
  time_begin();
  assert(rtcReads == 1 && !isTimeSynced());

  // A delayed RTC recovery seeds the clock from the same successful read.
  rtcReadable = true;
  uptimeMs = 30000;
  time_loop();
  assert(rtcReads == 2 && rtcWrites == 0 && founderClock::epoch() == RtcTime);
  assert(strcmp(time_getSourceName(), "rtc") == 0);

  // An invalid notification cannot authorize a write of the RTC-sourced time.
  notifySync(0);
  time_loop();
  assert(rtcWrites == 0 && strcmp(time_getSourceName(), "rtc") == 0);

  // A valid notification and current wall clock authorize the first write.
  wallClock = NtpTime;
  notifySync(NtpTime);
  time_loop();
  assert(rtcWrites == 1 && lastRtcWrite == NtpTime && rtc_lastWriteOk());
  assert(strcmp(time_getSourceName(), "ntp") == 0);

  // An out-of-range system clock must not wrap to a valid RTC epoch.
  wallClock = time_t(uint64_t(UINT32_MAX) + 1 + RtcTime);
  uptimeMs += 21600000UL;
  time_loop();
  assert(!isTimeSynced() && rtcWrites == 1 && rtc_hasValidTime());

  // A later valid synchronization writes again without waiting out the retry.
  wallClock = NtpTime + 120;
  notifySync(NtpTime + 120);
  time_loop();
  assert(rtcWrites == 2 && lastRtcWrite == NtpTime + 120 && isTimeSynced());
  time_loop();
  assert(rtcWrites == 2);
  std::cout << "Founder RTC recovery, SNTP notification and bounded RTC write passed\n";
}
