#include <Arduino.h>
#include <Preferences.h>
#include <atomic>
#include <esp_sntp.h>
#include <esp_timer.h>
#include <sys/time.h>
#include <time.h>

#include "config.h"
#include "controller/clock.h"
#include "controller/rtc.h"
#include "controller/storage_readback.h"
#include "modules/time_sync.h"
static Preferences settings;
static uint8_t zoneIndex = 0;
static bool zoneValid = true, rtcSettingValid = true;
static bool enabled = true, settingsOk = false, valid = false, readOk = false, writeOk = false,
            bootRtc = false;
static founderClock::RtcBootSample initialRtc = {};
static std::atomic<uint32_t> ntpReceived{0};
static bool ntpKnown = false;
static uint32_t manualEpoch = 0;
static int64_t manualStartedUs = 0;
static constexpr uint32_t ProbeIntervalMs = 30000;
static constexpr uint32_t WriteIntervalMs = 6 * 60 * 60 * 1000;
static uint32_t lastProbe = 0, lastWrite = 0;
static uint32_t validatedEpoch(time_t stamp) {
  return stamp >= time_t(rv3032::EarliestEpoch) && uint64_t(stamp) <= UINT32_MAX ? uint32_t(stamp) : 0;
}
static void synced(timeval* time) {
  if (time && validatedEpoch(time->tv_sec)) ntpReceived.store(1, std::memory_order_relaxed);
}
static void readRtc(founderClock::RtcBootSample* sample = nullptr) {
  uint32_t stamp = 0;
  readOk = enabled && founderRtc::read(stamp);
  valid = readOk;
  if (!readOk || ntpKnown || bootRtc || manualEpoch) return;
  timeval tv = {};
  tv.tv_sec = stamp;
  if (!stamp || validatedEpoch(tv.tv_sec) != stamp) return;
  // Timestamp before setting the clock so uptime bounds its possible advance.
  const uint32_t startMs = sample ? uint32_t(esp_timer_get_time() / 1000) : 0;
  if (settimeofday(&tv, nullptr) == 0) {
    bootRtc = true;
    if (sample) *sample = {stamp, startMs, founderRtc::backupConfigured()};
  }
}
founderClock::RtcBootSample founderClock::rtcBootSample() {
  return initialRtc;
}
void time_begin() {
  settingsOk = settings.begin("founder-time", false);
  uint8_t rtcMode = 1;
  using founderStorage::KeyState;
  const auto policy = settingsOk ? founderStorage::probeKey(settings, "rtc-policy") : KeyState::Inconsistent;
  rtcSettingValid = policy != KeyState::Inconsistent;
  if (policy == KeyState::Present) {
    uint8_t record[2] = {};
    rtcSettingValid = settings.getBytesLength("rtc-policy") == sizeof(record) &&
                      settings.getBytes("rtc-policy", record, sizeof(record)) == sizeof(record) &&
                      record[0] <= 1 && record[1] == uint8_t(~record[0]);
    rtcMode = record[0];
  } else if (policy == KeyState::Missing) {
    // An uncertain policy lookup must not fall back to an older opt-in.
    const auto legacy = founderStorage::probeKey(settings, "rtc");
    if (legacy == KeyState::Present) rtcMode = settings.getUChar("rtc", UINT8_MAX);
    rtcSettingValid = legacy != KeyState::Inconsistent && rtcMode <= 1;
  }
  enabled = rtcSettingValid && rtcMode == 1;
  zoneIndex = 0;
  const auto savedZone = settingsOk ? founderStorage::probeKey(settings, "timezone") : KeyState::Missing;
  zoneValid = savedZone != KeyState::Inconsistent;
  if (savedZone == KeyState::Present) {
    uint8_t record[2] = {};
    zoneValid = settings.getBytesLength("timezone") == sizeof(record) &&
                settings.getBytes("timezone", record, sizeof(record)) == sizeof(record) &&
                record[0] < founderClock::TimezoneCount && record[1] == uint8_t(~record[0]);
    if (zoneValid) zoneIndex = record[0];
  }
  // The backup/charger configuration applies even when calendar use is disabled.
  founderRtc::begin();
  const char* zone = founderClock::Timezones[zoneIndex].posix;
  if (setenv("TZ", zone, 1) != 0) zoneValid = false;
  tzset();
  // Later probes may recover the clock, but cannot supply startup evidence.
  if (enabled) readRtc(&initialRtc);
  sntp_set_time_sync_notification_cb(synced);
  configTzTime(zone, "pool.ntp.org");
}
void time_loop() {
  const uint32_t now = millis();
  const bool pendingSync = ntpReceived.exchange(0, std::memory_order_relaxed);
  const uint32_t syncStamp = pendingSync ? validatedEpoch(time(nullptr)) : 0;
  const bool networkSync = syncStamp != 0;
  if (networkSync) {
    ntpKnown = true;
    manualEpoch = 0;
  }
  if (now - lastProbe >= ProbeIntervalMs) {
    lastProbe = now;
    if (!founderRtc::backupConfigured()) {
      founderRtc::begin();
    }
    if (enabled) readRtc();
  }
  if (enabled && ntpKnown &&
      (networkSync || now - lastWrite >= WriteIntervalMs ||
       (!writeOk && now - lastWrite >= ProbeIntervalMs))) {
    lastWrite = now;
    const uint32_t stamp = networkSync ? syncStamp : validatedEpoch(time(nullptr));
    writeOk = false;
    if (stamp && stamp <= rv3032::LatestEpoch) {
      writeOk = founderRtc::write(stamp);
      valid = writeOk;
    }
  }
}
static tm local() {
  const time_t now = founderClock::epoch();
  tm t = {};
  localtime_r(&now, &t);
  return t;
}
uint32_t founderClock::epoch() {
  if (manualEpoch) {
    const uint64_t stamp = uint64_t(manualEpoch) + (esp_timer_get_time() - manualStartedUs) / 1000000;
    return stamp <= UINT32_MAX ? uint32_t(stamp) : 0;
  }
  return bootRtc || ntpKnown ? validatedEpoch(time(nullptr)) : 0;
}
bool founderClock::manualTimeAvailable() {
  return !ntpReceived.load(std::memory_order_relaxed) &&
         (!ntpKnown || !validatedEpoch(time(nullptr)));
}
bool founderClock::manualRtcWriteAvailable() {
  return settingsOk && enabled && founderRtc::present() && manualTimeAvailable();
}
bool founderClock::setManualEpoch(uint32_t stamp, bool writeRtc) {
  if (!canSetManualEpoch(stamp, writeRtc)) return false;
  if (writeRtc) {
    lastWrite = millis();
    writeOk = founderRtc::write(stamp);
    valid = writeOk;
    if (!writeOk) return false;
  }
  manualStartedUs = esp_timer_get_time();
  manualEpoch = stamp;
  return true;
}
bool isTimeSynced() {
  return founderClock::epoch() != 0;
}
founderClock::CalendarTime founderClock::calendar() {
  return calendarAt(epoch());
}
int getHour() {
  return isTimeSynced() ? local().tm_hour : 0;
}
int getMinute() {
  return isTimeSynced() ? local().tm_min : 0;
}
int getYearDay() {
  return isTimeSynced() ? local().tm_yday : -1;
}
int getDateKey() {
  tm t = local();
  return isTimeSynced() ? (t.tm_year + 1900) * 1000 + t.tm_yday : -1;
}
unsigned long getEpochSeconds() {
  return founderClock::epoch();
}
unsigned long long getEpochMillis() {
  return uint64_t(getEpochSeconds()) * 1000;
}
unsigned founderClock::timezoneIndex() {
  return zoneValid ? zoneIndex : TimezoneCount;
}
const char* founderClock::timezoneName() {
  return zoneValid ? Timezones[zoneIndex].name : nullptr;
}
bool founderClock::setTimezone(unsigned index) {
  if (!settingsOk || index >= TimezoneCount) return false;
  if (zoneValid && index == zoneIndex) return true;
  const uint8_t record[] = {uint8_t(index), uint8_t(~index)};
  if (!founderStorage::saveFixed(settings, "timezone", record, zoneValid)) return false;
  zoneValid = setenv("TZ", Timezones[index].posix, 1) == 0;
  if (zoneValid) {
    tzset();
    zoneIndex = index;
  }
  return zoneValid;
}
bool time_settingsReady() {
  return settingsOk && zoneValid && rtcSettingValid;
}
bool rtc_isEnabled() {
  return enabled;
}
bool rtc_isPresent() {
  return founderRtc::present();
}
bool rtc_hasValidTime() {
  return valid;
}
bool rtc_wasUsedForBoot() {
  return bootRtc;
}
bool rtc_lastReadOk() {
  return readOk;
}
bool rtc_lastWriteOk() {
  return writeOk;
}
const char* time_getSourceName() {
  return manualEpoch ? "manual" : ntpKnown ? "ntp" : bootRtc ? "rtc" : "none";
}
bool rtc_setEnabled(bool value) {
  const uint8_t mode = value ? 1 : 0;
  const uint8_t record[] = {mode, uint8_t(~mode)};
  if (!settingsOk || !founderStorage::saveFixed(settings, "rtc-policy", record, rtcSettingValid)) {
    if (!rtcSettingValid) enabled = valid = readOk = writeOk = false;
    return false;
  }
  const bool wasEnabled = enabled;
  enabled = value;
  if (enabled && !wasEnabled) {
    lastProbe = millis();
    if (!founderRtc::backupConfigured()) founderRtc::begin();
    readRtc();
  } else if (enabled && !ntpKnown && !bootRtc) {
    readRtc();
  }
  if (!enabled) {
    readOk = false;
    valid = false;
  }
  return true;
}
