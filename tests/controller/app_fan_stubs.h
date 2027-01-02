#pragma once

FanCommandUsage fanHw_commandUsage(int fan) {
  return testFanUsage[fan - 1];
}
static int simulatedFanPwm[2]{};
void fanHw_writePwm(int fan, int pwm) {
  simulatedFanPwm[fan - 1] = pwm;
}
int fanHw_getPwm(int fan) {
  return simulatedFanPwm[fan - 1];
}
int getFanPercent() {
  return fanHw_getPwm(1) * 100 / 255;
}
int getFan2Percent() {
  return fanHw_getPwm(2) * 100 / 255;
}
int getFanTargetPercent() {
  return 0;
}
int getFan2TargetPercent() {
  return 0;
}
int getFanRPM() {
  return 0;
}
int getFan2RPM() {
  return 0;
}
bool fan_hasTachoFault() {
  return false;
}
bool fan_getTachoFault(int fan) {
  return fan == 1 && simulatedFanFault;
}
const char* fan_getModeName(int) {
  return "REST";
}
const char* fan_getReasonName(int) {
  return "REST";
}
void fan_preinit() {}
bool fan_startTest(int, int) {
  fanUnderTest = true;
  return true;
}
bool fan_setTestLevel(int) { return fanUnderTest; }
bool fan_testing() { return fanUnderTest; }
void fan_stopTest() { fanUnderTest = false; }
void fan_forceOff() {
  fanUnderTest = false;
  fanHw_writePwm(1, 0);
  fanHw_writePwm(2, 0);
  ++outputDriverWrites;
}
bool fanPolicy_channelReady(int fan) {
  return (fan == 1 || fan == 2) && policyHealthy[fan - 1];
}
bool fanPolicy_settingsReady() { return policyHealthy[0] && policyHealthy[1]; }
bool fanPolicy_reset(int fan) {
  if (failPolicyRepair || (fan != 1 && fan != 2)) return false;
  return policyHealthy[fan - 1] = true;
}
bool fan_setDemand(int fan, int percent) {
  ++outputDriverWrites;
  if (percent > 0) ++positiveFanWrites;
  manualFans[fan - 1] = percent;
  return true;
}
bool fan_setManual(int fan, int percent, bool) {
  ++outputDriverWrites;
  if (percent > 0) ++positiveFanWrites;
  manualFans[fan - 1] = percent;
  return !failFanSave;
}
bool fan_setAuto(int, bool) {
  ++outputDriverWrites;
  return true;
}
bool fanPolicy_applyJson(const String&, String&) {
  return false;
}
int fanPolicy_extractFan(const String&) {
  return 1;
}
bool fan_applyPolicyConfig(int) {
  return true;
}
bool fanControl_appendJson(String& j) {
  return j.concat("\"fan_control\":{}");
}
