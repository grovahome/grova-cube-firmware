#include <Wire.h>
#include <driver/timer.h>
#include <driver/ledc.h>

#include <cassert>
#include <cstdlib>
#include <iostream>
#include <limits>

#include "boards/grova_core_s3.h"
#include "boards/led_pwm_qualification.h"
#include "device_identity.h"
#include "drivers/ssd1317.h"
#include "drivers/ssd1317_protocol.h"
#include "controller/i2c_bus.h"
#include "controller/clock.h"
#include "controller/output_policy.h"
#include "controller/outputs.h"
#include "controller/timed_digital.h"
#include "controller/rtc.h"
#include "controller/rtc_codec.h"
#include "modules/signal_registry.h"
static unsigned long nowMs = 500;
void delay(unsigned long ms) {
  nowMs += ms;
}
unsigned long millis() {
  return nowMs;
}
static int pins[49] = {}, pwm[4] = {};
static bool failPwm = false;
void digitalWrite(int pin, int v) {
  assert(pin >= 0 && pin < 49);
  pins[pin] = v;
}
void pinMode(int, int) {}
double ledcSetup(int, double f, int) {
  return failPwm ? 0 : f;
}
void ledcAttachPin(int, int) {}
void ledcWrite(int ch, int v) {
  assert(ch >= 2 && ch <= 3);
  pwm[ch] = v;
}
void neopixelWrite(int, int, int, int) {}

static void testBusCutoffs() {
  assert(Wire.timeoutMs == 40);
  // Consume the configured Wire timeout inside the failing transaction.
  // Only the periodic interrupt runs while the loop is waiting.
  const auto before = nowMs;
  const auto count = founderDigital::cutoffTiming().deadlineCount;
  Wire.onTimeout = [](int timeout) {
    for (int tick = 1; tick <= timeout; ++tick) {
      ++nowMs;
      testTimer::fire();
      assert(pins[founder::OUT12_1] == LOW);
      assert(pins[founder::OUT5_1] == (tick < 20 ? HIGH : LOW));
      assert(pins[founder::OUT12_2] == (tick < timeout ? HIGH : LOW));
    }
  };
  for (const int port : {-1, 3}) {
    assert(founderDigital::pulse(0, 1));
    assert(founderDigital::pulse(1, 20));
    assert(founderDigital::pulse(2, Wire.timeoutMs));
    assert(pins[founder::OUT12_1] && pins[founder::OUT5_1] && pins[founder::OUT12_2]);
    {
      founderBus::Scope bus(port);
      assert(bus);
      Wire.rootTimeoutAddress = port < 0 ? 0x44 : -1;
      Wire.timedOutMask = port < 0 ? 0 : 8;
      assert(founderBus::probeAddress(0x44) == founderBus::ProbeResult::Failed);
    }
    assert(Wire.mask == 0 && founderBus::hasMux());
    Wire.rootTimeoutAddress = -1;
    Wire.timedOutMask = 0;
    founderBus::Scope recovered;
    assert(recovered && founderBus::probe(founder::RTC_ADDRESS));
    const auto timing = founderDigital::cutoffTiming();
    for (const auto& output : timing.outputs) assert(output.lastLagUs == 0);
  }
  Wire.onTimeout = nullptr;
  assert(nowMs == before + 80 && founderDigital::cutoffTiming().deadlineCount == count + 6);
  std::cout << "Root and mux Wire timeouts: six in-transaction digital cutoffs and bus recovery passed\n";
}

static void checkCalendarSnapshot() {
#ifdef _WIN32
  assert(_putenv_s("TZ", "UTC0") == 0);
  _tzset();
#else
  assert(setenv("TZ", "UTC0", 1) == 0);
  tzset();
#endif
  const auto before = founderClock::calendarAt(1704067199);
  const auto after = founderClock::calendarAt(1704067200);
  assert(before.epoch + 1 == after.epoch);
  assert(before.minute == 1439 && before.dayKey == 2023364 && before.date == 20231231 && before.weekday == 6);
  assert(after.minute == 0 && after.dayKey == 2024000 && after.date == 20240101 && after.weekday == 0);
  const auto unknown = founderClock::calendarAt(0);
  assert(!unknown.epoch && unknown.minute == 1440 && unknown.dayKey == -1);
}

int main(int argc, char**) {
  checkCalendarSnapshot();
  if (argc > 1) {
    testTimer::fail = true;
    founderOutputs::preinit();
    founderOutputs::begin();
    assert(!founderOutputs::ready());
    founderOutputs::interlock(false, false);
    assert(!founderOutputs::set("OUT12_1", 100));
    return 0;
  }
  // Same manufacturer bytes must not collide across boards.
  char first[13], second[13];
  grovaMacSuffix(0x112233AABBCCULL, first);
  grovaMacSuffix(0x445566AABBCCULL, second);
  assert(std::string(first) == "CCBBAA332211" && std::string(first) != second);
  uint8_t init[32], canvas[ssd1317::BufferSize] = {};
  size_t length = ssd1317::initCommands(init, 80);
  assert(length <= 32 && init[0] == 0xFD && init[1] == 0x12 && init[8] == 80);
  canvas[0] = 0x80;
  canvas[7 * 16 + 15] = 1;
  canvas[8 * 16] = 0x80;
  assert(ssd1317::pageByte(canvas, 0, 0) == 1);
  assert(ssd1317::pageByte(canvas, 127, 0) == 128);
  assert(ssd1317::pageByte(canvas, 0, 1) == 1);
  assert(ssd1317::pageByte(canvas, 1, 0) == 0);
  assert(ssd1317::portraitPageByte(canvas, 63, 0) == 1);
  assert(ssd1317::portraitPageByte(canvas, 56, 15) == 128);
  assert(ssd1317::portraitPageByte(canvas, 55, 0) == 1);
  assert(ssd1317::portraitPageByte(canvas, 0, 15) == 0);
  // Invalid dates, BCD and loss-of-time flags must never seed the system clock.
  uint8_t date[] = {0, 0, 0x12, 4, 0x29, 0x02, 0x24};
  uint32_t stamp = 0;
  assert(rv3032::decode(date, 0, 0, stamp));
  assert(stamp == 1709208000);
  for (uint8_t flag : {uint8_t(1), uint8_t(2), uint8_t(3)}) {
    assert(!rv3032::decode(date, flag, 0, stamp));
  }
  assert(!rv3032::decode(date, 0, 1, stamp));
  date[6] = 0x25;
  assert(!rv3032::decode(date, 0, 0, stamp));
  date[6] = 0x24;
  date[1] = 0x6a;
  assert(!rv3032::decode(date, 0, 0, stamp));
  date[1] = 0;
  date[3] = 7;
  assert(!rv3032::decode(date, 0, 0, stamp));
  date[3] = 4;
  for (uint32_t epoch : {1704067200UL, 1709208000UL, 1735689599UL, 4102444799UL}) {
    uint8_t encoded[7];
    uint32_t back = 0;
    assert(rv3032::encode(epoch, encoded));
    assert(rv3032::decode(encoded, 0, 0, back) && back == epoch);
  }
  uint8_t encoded[7];
  assert(!rv3032::encode(0, encoded));
  assert(!rv3032::encode(4102444800UL, encoded));
  // A transport error during the first probe leaves a possibly selected channel isolated from callers.
  Wire.mask = 8;
  Wire.muxProbeTimeout = true;
  founderBus::begin();
  assert(!strcmp(founderBus::muxStateName(), "unknown"));
  {
    founderBus::Scope direct;
    assert(!direct && !founderBus::hasMux() && Wire.mask == 8);
  }
  {
    founderBus::Scope downstream(0);
    assert(!downstream && Wire.mask == 8);
  }
  Wire.muxProbeTimeout = false;
  Wire.mux = false;
  Wire.mask = 0;
  founderBus::refresh();
  assert(!strcmp(founderBus::muxStateName(), "absent"));
  {
    founderBus::Scope direct;
    assert(direct && !founderBus::hasMux());
  }
  Wire.mux = true;
  Wire.mask = 8;
  // Bus scopes select exactly one channel and restore isolation, including failures.
  founderBus::refresh();
  assert(founderBus::hasMux() && Wire.mask == 0);
  assert(!strcmp(founderBus::muxStateName(), "available"));
  {
    founderBus::Scope channel(3);
    assert(channel && Wire.mask == 8);
    founderBus::Scope competing(1);
    assert(!competing);
  }
  assert(Wire.mask == 0);
  {
    founderBus::Scope invalid(8);
    assert(!invalid);
  }
  Wire.failMask = true;
  {
    founderBus::Scope broken(0);
    assert(!broken);
  }
  assert(!founderBus::hasMux());
  assert(!strcmp(founderBus::muxStateName(), "isolation_required"));
  Wire.failMask = false;
  {
    founderBus::Scope beforeRefresh(3);
    assert(!beforeRefresh && Wire.mask == 0);
  }
  founderBus::refresh();
  {
    founderBus::Scope channel(3);
    assert(channel && Wire.mask == 8);
    Wire.failMask = true;
  }
  assert(!founderBus::hasMux() && Wire.mask == 8);
  Wire.failMask = false;
  // An empty transmission can be acknowledged even if Wire rejected the mask byte.
  Wire.rejectMaskByte = true;
  {
    founderBus::Scope direct;
    assert(!direct && !founderBus::hasMux() && Wire.mask == 8);
  }
  Wire.rejectMaskByte = false;
  {
    founderBus::Scope direct;
    assert(direct && founderBus::hasMux() && Wire.mask == 0);
  }
  {
    founderBus::Scope recovered(3);
    assert(recovered && Wire.mask == 8);
    Wire.failMask = true;
  }
  assert(!founderBus::hasMux() && Wire.mask == 8);
  Wire.failMask = false;
  Wire.mux = false;
  founderBus::refresh();
  assert(!founderBus::hasMux());
  {
    founderBus::Scope direct;
    assert(!direct && Wire.mask == 8);
  }
  {
    founderBus::Scope downstream(0);
    assert(!downstream);
  }
  Wire.mux = true;
  founderBus::refresh();
  assert(founderBus::hasMux() && Wire.mask == 0);
  const unsigned muxWritesBeforeRoot = Wire.muxWrites;
  {
    founderBus::Scope direct;
    assert(direct && Wire.mask == 0);
  }
  assert(Wire.muxWrites == muxWritesBeforeRoot + 1);
  {
    founderBus::Scope channel(2);
    assert(channel && Wire.mask == 4);
  }
  assert(Wire.muxWrites == muxWritesBeforeRoot + 3 && Wire.mask == 0);
  // Actual production RTC driver configures backup with charging disabled.
  Wire.memory[0xC0] = 0x0F;
  assert(founderRtc::begin());
  assert(Wire.memory[0xC0] == 0x20);
  assert(Wire.memory[0x10] & 4);
  Wire.memory[0x0D] = 3;
  assert(!founderRtc::read(stamp));
  assert(founderRtc::write(1709208000));
  assert(founderRtc::read(stamp) && stamp == 1709208000);
  Wire.failRegister = 0x01;
  assert(!founderRtc::write(1735689599));
  assert(Wire.memory[0x11] & 1);
  assert(!founderRtc::read(stamp));
  Wire.failRegister = -1;
  assert(founderRtc::write(1709208000));
  Wire.rtcShortCalendar = true;
  assert(!founderRtc::write(1735689599));
  assert(Wire.memory[0x11] & 1);
  Wire.rtcShortCalendar = false;
  assert(!founderRtc::read(stamp));
  assert(founderRtc::write(1709208000));
  assert(founderRtc::read(stamp) && stamp == 1709208000);
  Wire.rootTimeoutAddress = founder::RTC_ADDRESS;
  assert(!founderRtc::read(stamp));
  assert(!founderRtc::present() && founderRtc::backupConfigured());
  Wire.rootTimeoutAddress = -1;
  assert(founderRtc::read(stamp) && founderRtc::backupConfigured());
  Wire.rtc = false;
  assert(!founderRtc::read(stamp));
  assert(!founderRtc::present() && !founderRtc::backupConfigured());
  Wire.rtc = true;
  Wire.memory[0xC0] = 0x0F;
  assert(founderRtc::read(stamp) && founderRtc::present() && !founderRtc::backupConfigured());
  Wire.failRegister = 0xC0;
  assert(!founderRtc::begin() && !founderRtc::backupConfigured());
  Wire.failRegister = -1;
  assert(founderRtc::begin() && founderRtc::backupConfigured() && Wire.memory[0xC0] == 0x20);
  // Drive the real generic output service: reboot/setup/Rest/OTA never replay output.
  founderOutputs::preinit();
  founderOutputs::begin();
  assert(!founderOutputs::set("OUT12_1", 100));
  founderOutputs::interlock(false, false);
  assert(founderOutputs::set("OUT12_1", 100) && pins[4] == 1);
  nowMs += 7;
  assert(founderOutputs::set("OUT12_1", 100));
  const auto steady = founderDigital::snapshot(0);
  assert(steady.on && steady.usage.starts == 1 && steady.usage.onMs == 7);
  assert(founderDigital::snapshot(1).usage.starts == 0);
  assert(!founderOutputs::set("OUT5_1", 50));
  assert(!founderOutputs::set("PUMP", 100));
  assert(!founderOutputs::set("0_10V_OUT_1", std::numeric_limits<float>::quiet_NaN()));
  assert(!founderOutputs::set("0_10V_OUT_1", 101));
  assert(founderOutputs::set("0_10V_OUT_1", 50) && pwm[2] == 2048);
  founderOutputs::interlock(true, false);
  assert(pins[4] == 0 && pwm[2] == 0);
  assert(!founderOutputs::set("OUT12_1", 100));
  assert(founderOutputs::set("OUT12_1", 0));
  assert(!founderOutputs::startTest(0, 50, 10000));
  assert(!founderOutputs::startTest(0, 100, 10001));
  const int8_t assignedOwners[5] = {0, -1, -1, -1, -1};
  const bool untimed[5] = {};
  founderOutputs::assignOwners(assignedOwners, untimed);
  assert(!founderOutputs::startTest(0, 100, 10000));
  assert(founderOutputs::startTest(1, 100, 10000));
  founderOutputs::interlock(true, false);
  assert(pins[5] == 1 && pins[4] == 0);
  assert(founderDigital::cutoffTiming().deadlineCount == 0);
  nowMs += 10000;
  testTimer::fire();
  assert(pins[5] == 0);
  const auto stopped = founderDigital::snapshot(1);
  assert(!stopped.on && stopped.usage.starts == 1 && stopped.usage.onMs == 10000);
  assert(founderDigital::snapshot(0).usage.onMs == 7);
  const auto exact = founderDigital::cutoffTiming();
  assert(exact.deadlineCount == 1 && exact.lastLagUs == 0 && exact.maxLagUs == 0);
  nowMs -= 10000;
  founderOutputs::stopTest();
  assert(founderDigital::pulse(0, 2) && founderDigital::pulse(2, 3));
  ++nowMs;
  founderDigital::set(0, true);
  assert(founderDigital::remainingMs(0) == 1);
  testTimer::fire();
  assert(pins[4] == 1 && pins[6] == 1 && founderDigital::cutoffTiming().deadlineCount == 1);
  nowMs += 4;
  testTimer::fire();
  const auto late = founderDigital::cutoffTiming();
  assert(pins[4] == 0 && pins[6] == 0);
  assert(late.deadlineCount == 3 && late.lastLagUs == 3000 && late.maxLagUs == 3000);
  assert(late.outputs[0].deadlineCount == 1 && late.outputs[0].lastLagUs == 3000);
  assert(late.outputs[1].deadlineCount == 1 && late.outputs[1].lastLagUs == 0);
  assert(late.outputs[2].deadlineCount == 1 && late.outputs[2].lastLagUs == 2000);
  assert(founderDigital::pulse(0, 2));
  founderDigital::set(0, false);
  nowMs += 2;
  testTimer::fire();
  assert(founderDigital::cutoffTiming().deadlineCount == 3);
  nowMs -= 7;
  testBusCutoffs();
  assert(founderOutputs::startTest(3, 50, 10000));
  founderOutputs::interlock(true, false);
  assert(pwm[2] == 2048 && pwm[3] == 0);
  assert(founderOutputs::setTestLevel(100) && pwm[2] == 4095);
  founderOutputs::interlock(false, true);
  assert(!founderOutputs::testing() && pwm[2] == 0);
  assert(!founderOutputs::startTest(3, 50, 10000));
  assert(!founderOutputs::set("OUT12_1", 100));
  founderOutputs::interlock(false, false);
  assert(pins[4] == 0 && pwm[2] == 0);
  assert(founderOutputs::set("0_10V_OUT_2", 100) && pwm[3] == 4095);
  // LED-001 shares neither the pump cutoff nor either 0-10 V duty register.
  founder::LedPwmHz = 1000;
  founder::LedPwmQualifiedMask = 5;
  const int8_t allOwners[5] = {0, 1, 2, 3, 4};
  const bool pumpOnFive[5] = {false, true, false, false, false};
  founderOutputs::assignOwners(allOwners, pumpOnFive, 5);
  assert(founderOutputs::setDevice(3, 3, 50) && founderOutputs::setDevice(4, 4, 100));
  assert(founderOutputs::pulseDevice(1, 1, 100));
  assert(founderOutputs::setDevice(0, 0, 100) && founderOutputs::setDevice(2, 2, 50));
  nowMs += 100;
  testTimer::fire();
  founderOutputs::serviceLeds(true);
  assert(!pins[5] && !founderOutputs::remainingMs(1));
  assert(pwm[2] == 2048 && pwm[3] == 4095 && testLed::duty[4] && testLed::duty[5]);
  assert(founderOutputs::setDevice(0, 0, 0));
  nowMs += 900;
  founderOutputs::serviceLeds(true);
  assert(!testLed::attached[4] && testLed::duty[5] == 512 && pwm[2] == 2048 && pwm[3] == 4095);
  founderOutputs::assignOwners(allOwners, untimed);
  assert(!testLed::attached[5] && !pins[6] && !pwm[2] && !pwm[3]);
  assert(!founderOutputs::setDevice(2, 2, 50));
  assert(founderOutputs::setDevice(2, 2, 100) && pins[6] == HIGH);
  assert(founderOutputs::setDevice(2, 2, 0) && pins[6] == LOW);
  const int8_t concurrentOwners[5] = {0, -1, -1, 1, -1};
  const bool timedChannels[5] = {true, false, false, false, false};
  founderOutputs::assignOwners(concurrentOwners, timedChannels);
  assert(founderOutputs::pulseDevice(0, 0, 500));
  assert(founderOutputs::setDevice(1, 3, 50));
  assert(founderOutputs::set("0_10V_OUT_2", 100));
  assert(!founderOutputs::set("OUT12_1", 100) && !founderOutputs::pulseDevice(1, 0, 1000));
  assert(founderOutputs::remainingMs(0) == 500 && pins[4] == 1 && pwm[2] == 2048);
  founderOutputs::inhibit();
  assert(founderOutputs::remainingMs(0) == 0 && pins[4] == 0 && pwm[2] == 0 && pwm[3] == 0);
  founderOutputs::interlock(false, false);
  assert(!founderOutputs::set("OUT12_2", 100));
  assert(!founderOutputs::pulseDevice(0, 0, 500) && !founderOutputs::setDevice(1, 3, 50));
  assert(!founderOutputs::startTest(4, 50, 10000));
  nowMs += 500;
  testTimer::fire();
  assert(pins[4] == 0 && pwm[2] == 0 && pwm[3] == 0);
  failPwm = true;
  founderOutputs::preinit();
  founderOutputs::begin();
  assert(!founderOutputs::ready());
  founderOutputs::interlock(false, false);
  assert(!founderOutputs::set("OUT12_1", 100));
  failPwm = false;
  // Sample timestamps must survive publishing; non-finite data invalidates signals.
  nowMs = 500;
  signalRegistry_begin();
  signalRegistry_publishAt(SIGNAL_CLIMATE_TEMPERATURE_C, 23, "sensor", 100);
  assert(signalRegistry_ageMs(SIGNAL_CLIMATE_TEMPERATURE_C) == 400);
  nowMs = 1000;
  assert(signalRegistry_ageMs(SIGNAL_CLIMATE_TEMPERATURE_C) == 900);
  signalRegistry_publish(SIGNAL_CLIMATE_TEMPERATURE_C, INFINITY, "bad");
  assert(!signalRegistry_read(SIGNAL_CLIMATE_TEMPERATURE_C).valid);
  GrovaSSD1317 oled;
  assert(oled.begin(0x3C, 80));
  assert(Wire.oledBytes == 1024);
  assert(!oled.begin(0x3C, 96));
  oled.drawPixel(0, 0, 1);
  Wire.failOledData = true;
  assert(!oled.display());
  Wire.failOledData = false;
  assert(oled.display());
  Wire.oled = false;
  assert(!oled.begin(0x3C, 80));
  std::cout << "Founder calendar, bus isolation, RTC failure, output interlock and sample "
               "freshness checks passed\n";
}
