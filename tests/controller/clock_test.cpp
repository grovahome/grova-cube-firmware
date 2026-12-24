#include <cassert>
#include <cstdint>
#include <cstring>
#include <iostream>

#include "controller/clock.h"
#include "controller/rtc.h"
#include "controller/rtc_codec.h"
#include "modules/time_sync.h"

#include <esp_sntp.h>
#include <esp_timer.h>
#include <Preferences.h>

static constexpr uint32_t RtcTime = 1796284800;
static constexpr uint32_t NtpTime = RtcTime + 90;
static unsigned long uptimeMs = 0;
static time_t wallClock = 0;
static unsigned rtcBegins = 0, rtcReads = 0, rtcWrites = 0;
static bool backupReady = true;
static uint32_t lastRtcWrite = 0;
static bool rtcReadable = false;
static bool setTimeFails = false;
static unsigned setTimeDelayMs = 0;
static bool rtcPresent = true, rtcWritable = true;
static void (*onSync)(timeval*) = nullptr;

unsigned long millis() { return uptimeMs; }
time_t testClockTime(time_t*) { return wallClock; }
int testClockSetTime(const timeval* value, const void*) {
  if (setTimeFails) return -1;
  wallClock = value->tv_sec;
  uptimeMs += setTimeDelayMs;
  return 0;
}
static std::string activeTimezone;
int testClockSetEnv(const char*, const char* value, int) { activeTimezone = value; return 0; }
void testClockApplyTimezone() {}
tm* testClockLocaltime(const time_t*, tm* output) { return output; }
void configTzTime(const char* zone, const char*) { assert(activeTimezone == zone); }
void sntp_set_time_sync_notification_cb(void (*callback)(timeval*)) { onSync = callback; }

namespace founderRtc {
bool begin() { ++rtcBegins; return backupReady; }
bool present() { return rtcPresent; }
bool backupConfigured() { return backupReady; }
bool read(uint32_t& stamp) {
  ++rtcReads;
  if (!rtcReadable) return false;
  stamp = RtcTime;
  return true;
}
bool write(uint32_t stamp) {
  ++rtcWrites;
  lastRtcWrite = stamp;
  return rtcWritable;
}
}  // namespace founderRtc

static void notifySync(uint32_t stamp) {
  timeval event{};
  event.tv_sec = stamp;
  assert(onSync);
  onSync(&event);
}

int main(int argc, char** argv) {
  if (argc == 3 && !strcmp(argv[1], "--boot-sample")) {
    const std::string mode = argv[2];
    rtcReadable = true;
    backupReady = mode != "backup-failed";
    setTimeFails = mode == "set-failed";
    if (mode == "disabled") testNvs::data["founder-time/rtc-policy"] = {0, 255};
    setTimeDelayMs = 5;
    uptimeMs = 1375;
    time_begin();
    if (mode == "disabled" || setTimeFails) {
      assert(!founderClock::rtcBootSample().epoch && !isTimeSynced());
      assert(rtcReads == unsigned(setTimeFails));
      setTimeFails = false;
      if (mode == "disabled") assert(rtc_setEnabled(true));
      else {
        uptimeMs = 30000;
        time_loop();
      }
      assert(rtc_wasUsedForBoot() && founderClock::epoch() == RtcTime);
      assert(!founderClock::rtcBootSample().epoch);
      return 0;
    }
    const auto sample = founderClock::rtcBootSample();
    assert(sample.epoch == RtcTime && sample.uptimeMs == 1375);
    assert(sample.backupConfigured == backupReady && rtcReads == 1 && rtcWrites == 0);
    backupReady = true;
    uptimeMs = 30000;
    wallClock = NtpTime;
    notifySync(NtpTime);
    time_loop();
    assert(rtcReads == 2 && rtcWrites == 1 && lastRtcWrite == NtpTime);
    assert(founderClock::epoch() == NtpTime && rtc_setEnabled(false));
    const auto retained = founderClock::rtcBootSample();
    assert(retained.epoch == RtcTime && retained.uptimeMs == 1375);
    assert(retained.backupConfigured == sample.backupConfigured);
    return 0;
  }
  if (argc > 1 && !strcmp(argv[1], "--timezone")) {
    time_begin();
    assert(time_settingsReady() && !strcmp(founderClock::timezoneName(), "Europe/Berlin"));
    for (unsigned i = 1; i < founderClock::TimezoneCount; ++i) {
      assert(founderClock::setTimezone(i));
      time_begin();
      assert(activeTimezone == founderClock::Timezones[i].posix);
      assert(!strcmp(founderClock::timezoneName(), founderClock::Timezones[i].name));
    }
    testNvs::failWrites = true;
    assert(!founderClock::setTimezone(0) && !strcmp(founderClock::timezoneName(), "Asia/Tokyo"));
    testNvs::failWrites = false;
    testNvs::data.at("founder-time/timezone")[1] ^= 1;
    time_begin();
    assert(!time_settingsReady() && !founderClock::timezoneName());
    assert(founderClock::setTimezone(0) && time_settingsReady());
    time_begin();
    assert(!strcmp(founderClock::timezoneName(), "Europe/Berlin"));
    return 0;
  }
  if (argc > 1 && !strcmp(argv[1], "--clock-readback")) {
    time_begin();
    assert(time_settingsReady() && rtc_isEnabled());
    assert(rtc_setEnabled(false));
    const auto reads = rtcReads;
    for (int fault = 0; fault < 3; ++fault) {
      const auto inject = [fault](const std::string& key) {
        auto& bytes = testNvs::data.at(key);
        if (fault == 0) testNvs::failReadKey = key;
        if (fault == 1) bytes.pop_back();
        if (fault == 2) bytes = {0, 255};  // Valid complement, wrong value.
      };
      testNvs::afterWrite = inject;
      assert(!founderClock::setTimezone(1));
      testNvs::afterWrite = {};
      testNvs::failReadKey.clear();
      assert(!time_settingsReady() && !founderClock::timezoneName());
      assert(founderClock::timezoneIndex() == founderClock::TimezoneCount);
      assert(founderClock::setTimezone(0) && time_settingsReady());
      testNvs::afterWrite = inject;
      assert(!rtc_setEnabled(true));
      testNvs::afterWrite = {};
      testNvs::failReadKey.clear();
      assert(!time_settingsReady() && !rtc_isEnabled() && rtcReads == reads);
      assert(rtc_setEnabled(false) && time_settingsReady());
    }
    time_begin();
    assert(time_settingsReady() && !rtc_isEnabled() && founderClock::timezoneIndex() == 0);
    assert(rtc_setEnabled(true));
    testNvs::failReadKey = "founder-time/rtc-policy";
    assert(!rtc_setEnabled(false) && !rtc_isEnabled() && !time_settingsReady());
    assert(!founderClock::manualRtcWriteAvailable() && !rtc_hasValidTime());
    testNvs::failReadKey.clear();
    assert(rtc_setEnabled(false) && time_settingsReady());
    return 0;
  }
  if (argc == 3 && !strcmp(argv[1], "--clock-commit")) {
    const bool zone = !strcmp(argv[2], "timezone");
    assert(zone || !strcmp(argv[2], "rtc-policy"));
    time_begin();
    assert(time_settingsReady() && rtc_isEnabled() && founderClock::timezoneIndex() == 0);
    const std::string key = std::string("founder-time/") + argv[2];
    testNvs::failCommitKey = key;
    assert(!(zone ? founderClock::setTimezone(1) : rtc_setEnabled(false)));
    assert(testNvs::data.at(key).front() == (zone ? 1 : 0));
    assert(!time_settingsReady());
    if (zone) assert(!founderClock::timezoneName());
    else assert(!rtc_isEnabled() && !founderClock::manualRtcWriteAvailable());
    testNvs::failCommitKey.clear();
    time_begin();
    assert(time_settingsReady() && rtc_isEnabled() == zone);
    assert(founderClock::timezoneIndex() == (zone ? 1 : 0));
    return 0;
  }
  if (argc == 3 && !strcmp(argv[1], "--clock-probe")) {
    const std::string key = argv[2];
    const bool zone = key == "timezone";
    assert(zone || key == "rtc-policy" || key == "rtc");
    // An older enabled flag must not override a newer checked opt-out.
    testNvs::data["founder-time/rtc"] = {uint8_t(key == "rtc-policy")};
    if (key != "rtc") testNvs::data["founder-time/rtc-policy"] = {0, 255};
    testNvs::data["founder-time/timezone"] = {1, 254};
    const auto saved = testNvs::data;
    testNvs::missKeyOnce = "founder-time/" + key;
    rtcReadable = true;
    time_begin();
    assert(!rtc_isEnabled() && !rtcReads && !wallClock);
    assert(!time_settingsReady() && testNvs::data == saved);
    assert(founderClock::timezoneIndex() == (zone ? founderClock::TimezoneCount : 1));
    time_begin();
    assert(time_settingsReady() && founderClock::timezoneIndex() == 1);
    assert(!rtc_isEnabled() && !rtcReads && !wallClock && testNvs::data == saved);
    return 0;
  }
  if (argc > 1 && !strcmp(argv[1], "--invalid-rtc-setting")) {
    auto& mode = testNvs::data["founder-time/rtc"];
    rtcReadable = true;
    for (const std::vector<uint8_t>& damaged : std::vector<std::vector<uint8_t>>{{2}, {255}, {1, 0}}) {
      testNvs::data.erase("founder-time/rtc-policy");
      mode = damaged;
      time_begin();
      assert(!time_settingsReady() && !rtc_isEnabled() && rtcReads == 0);
      assert(mode == damaged && !founderClock::manualRtcWriteAvailable());
      testNvs::failWrites = true;
      assert(!rtc_setEnabled(true) && !time_settingsReady() && mode == damaged);
      testNvs::failWrites = false;
      assert(rtc_setEnabled(false) && time_settingsReady());
      time_begin();
      assert(time_settingsReady() && !rtc_isEnabled() && rtcReads == 0);
    }
    assert(rtc_setEnabled(true) && rtcReads == 1);
    time_begin();
    assert(time_settingsReady() && rtc_isEnabled() && rtcReads == 2);
    mode = {1};
    auto& saved = testNvs::data.at("founder-time/rtc-policy");
    const auto valid = saved;
    assert(valid.size() == 2);
    for (unsigned index = 0; index < valid.size(); ++index) {
      for (unsigned mask = 1; mask <= UINT8_MAX; ++mask) {
        saved = valid;
        saved[index] ^= mask;
        const auto damaged = saved;
        time_begin();
        assert(!time_settingsReady() && !rtc_isEnabled() && rtcReads == 2 && saved == damaged);
      }
    }
    for (const std::vector<uint8_t>& truncated : std::vector<std::vector<uint8_t>>{{}, {1}, {1, 254, 0}}) {
      saved = truncated;
      time_begin();
      assert(!time_settingsReady() && !rtc_isEnabled() && rtcReads == 2 && saved == truncated);
    }
    testNvs::failWrites = true;
    assert(!rtc_setEnabled(true) && !time_settingsReady() && rtcReads == 2);
    testNvs::failWrites = false;
    assert(rtc_setEnabled(false));
    time_begin();
    assert(time_settingsReady() && !rtc_isEnabled() && rtcReads == 2);
    return 0;
  }
  if (argc > 1 && !strcmp(argv[1], "--disabled-rtc")) {
    Preferences stored;
    assert(stored.begin("founder-time", false) && stored.putBool("rtc", false) == 1);
    backupReady = false;
    rtcReadable = true;
    time_begin();
    uptimeMs = 30000;
    time_loop();
    assert(!rtc_isEnabled() && !isTimeSynced());
    assert(rtcBegins == 2 && rtcReads == 0 && rtcWrites == 0);
    testNvs::failWrites = true;
    assert(!rtc_setEnabled(true) && !rtc_isEnabled());
    assert(rtcBegins == 2 && rtcReads == 0 && rtcWrites == 0);
    testNvs::failWrites = false;
    wallClock = NtpTime;
    notifySync(NtpTime);
    time_loop();
    assert(founderClock::epoch() == NtpTime && rtcWrites == 0);
    assert(rtc_setEnabled(true));
    assert(rtcBegins == 3 && rtcReads == 1 && rtc_hasValidTime() && founderClock::epoch() == NtpTime);
    time_loop();
    assert(rtcBegins == 3 && rtcReads == 1 && rtcWrites == 1 && lastRtcWrite == NtpTime);
    assert(rtc_setEnabled(false));
    uptimeMs += 21600000UL;
    time_loop();
    assert(rtcBegins == 4 && rtcReads == 1 && rtcWrites == 1);
    std::cout << "Disabled Founder RTC retains backup setup, gates calendar access and preserves NTP on enable\n";
    return 0;
  }
  time_begin();
  assert(rtcReads == 1 && !isTimeSynced());
  if (argc > 1 && !strcmp(argv[1], "--manual-rtc")) {
    rtcPresent = false;
    assert(!founderClock::manualRtcWriteAvailable() && !founderClock::setManualEpoch(RtcTime, true));
    rtcPresent = true;
    assert(rtc_setEnabled(false));
    assert(!founderClock::manualRtcWriteAvailable() && !founderClock::setManualEpoch(RtcTime, true));
    assert(rtc_setEnabled(true) && founderClock::manualRtcWriteAvailable());
    assert(!founderClock::setManualEpoch(rv3032::LatestEpoch + 1, true));
    assert(founderClock::setManualEpoch(RtcTime - 10) && rtcWrites == 0);
    rtcWritable = false;
    assert(!founderClock::setManualEpoch(RtcTime, true) && rtcWrites == 1);
    assert(!rtc_lastWriteOk() && founderClock::epoch() == RtcTime - 10);
    rtcWritable = true;
    assert(founderClock::setManualEpoch(RtcTime, true) && rtcWrites == 2);
    assert(rtc_lastWriteOk() && rtc_hasValidTime() && lastRtcWrite == RtcTime);
    assert(founderClock::epoch() == RtcTime && wallClock == 0);
    wallClock = NtpTime;
    notifySync(NtpTime);
    assert(!founderClock::manualRtcWriteAvailable() && !founderClock::setManualEpoch(RtcTime, true));
    assert(rtcWrites == 2);
    time_loop();
    assert(lastRtcWrite == NtpTime && rtcWrites == 3 && founderClock::epoch() == NtpTime);
    std::cout << "Founder explicitly verified manual RTC time, preserved RAM time on failure and switched to NTP\n";
    return 0;
  }

  // A delayed RTC recovery seeds the clock from the same successful read.
  rtcReadable = true;
  uptimeMs = 30000;
  time_loop();
  assert(rtcReads == 2 && rtcWrites == 0 && founderClock::epoch() == RtcTime);
  assert(rtc_wasUsedForBoot() && !founderClock::rtcBootSample().epoch);
  assert(strcmp(time_getSourceName(), "rtc") == 0);

  // An invalid notification cannot authorize a write of the RTC-sourced time.
  notifySync(0);
  time_loop();
  assert(rtcWrites == 0 && strcmp(time_getSourceName(), "rtc") == 0);

  // A manual clock uses monotonic time and leaves the system and RTC clocks intact.
  assert(founderClock::manualTimeAvailable());
  assert(!founderClock::setManualEpoch(rv3032::EarliestEpoch - 1));
  assert(!founderClock::setManualEpoch(rv3032::LatestEpoch + 1));
  assert(founderClock::setManualEpoch(rv3032::EarliestEpoch));
  assert(founderClock::epoch() == rv3032::EarliestEpoch);
  assert(founderClock::setManualEpoch(rv3032::LatestEpoch));
  assert(founderClock::epoch() == rv3032::LatestEpoch);
  assert(founderClock::setManualEpoch(RtcTime + 30));
  simulatedTimerOffsetUs += 2130000;
  time_loop();
  assert(founderClock::epoch() == RtcTime + 32 && wallClock == RtcTime && rtcWrites == 0);
  assert(isTimeSynced() && strcmp(time_getSourceName(), "manual") == 0);

  // A valid notification and current wall clock authorize the first write.
  wallClock = NtpTime;
  notifySync(NtpTime);
  assert(!founderClock::manualTimeAvailable());
  assert(!founderClock::setManualEpoch(RtcTime));
  time_loop();
  assert(rtcWrites == 1 && lastRtcWrite == NtpTime && rtc_lastWriteOk());
  assert(strcmp(time_getSourceName(), "ntp") == 0);
  assert(founderClock::epoch() == NtpTime && !founderClock::setManualEpoch(RtcTime));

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

  // The system epoch can represent dates beyond the hardware calendar.
  uint8_t registers[7] = {};
  uint32_t decoded = 0;
  assert(rv3032::encode(rv3032::LatestEpoch, registers));
  assert(rv3032::decode(registers, 0, 0, decoded) && decoded == rv3032::LatestEpoch);
  assert(!rv3032::encode(rv3032::LatestEpoch + 1, registers));
  wallClock = rv3032::LatestEpoch;
  uptimeMs += 21600000u;
  time_loop();
  assert(rtcWrites == 3 && lastRtcWrite == rv3032::LatestEpoch);
  wallClock = time_t(rv3032::LatestEpoch) + 1;
  uptimeMs += 21600000u;
  time_loop();
  assert(rtcWrites == 3 && !rtc_lastWriteOk() && rtc_hasValidTime() && isTimeSynced());

  const uint32_t beforeWrap = UINT32_MAX - 1000;
  uptimeMs = beforeWrap;
  wallClock = NtpTime + 180;
  notifySync(NtpTime + 180);
  time_loop();
  const unsigned previousReads = rtcReads;
  assert(rtcWrites == 4 && lastRtcWrite == NtpTime + 180);
  uptimeMs = beforeWrap + 29999u;
  time_loop();
  assert(rtcReads == previousReads && rtcWrites == 4);
  ++uptimeMs;
  time_loop();
  assert(rtcReads == previousReads + 1 && rtcWrites == 4);
  uptimeMs = beforeWrap + 21599999u;
  time_loop();
  assert(rtcWrites == 4);
  ++uptimeMs;
  time_loop();
  assert(rtcWrites == 5);
  std::cout << "Founder RTC recovery, SNTP notification and bounded RTC write passed\n";
}
