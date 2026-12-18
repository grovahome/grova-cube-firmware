#include <Arduino.h>
#include <ArduinoOTA.h>
#include <Update.h>
#include <WiFi.h>
#include <esp_ota_ops.h>
#include <fstream>
#include <iostream>
#include <iterator>
#include "modules/rest_mode.h"
#include "modules/wifi_ota.h"

extern bool otaOutputsInhibited, otaFansStopped;
char testLegacySsid[33] = "", testLegacyPassword[65] = "";
static unsigned long now = 0;
unsigned long millis() { return now; }

static std::vector<uint8_t> load(const char* path) {
  std::ifstream source(path, std::ios::binary);
  assert(source);
  return {std::istreambuf_iterator<char>(source), {}};
}

static void stage(std::vector<uint8_t> data, bool accepted, bool header = true, unsigned failRead = 0) {
  testOta::reads = 0;
  testOta::failRead = failRead;
  testOta::image = data;
  memset(testOta::image.data(), 0xff, 16);  // Held back by Update.
  const unsigned before = Update.aborts;
  Update.announced = data.size();
  ArduinoOTA.start();
  ArduinoOTA.progress(0, data.size());
  assert(Update.aborts == before);
  grovaOtaHeldHeader = header ? data.data() : nullptr;
  ArduinoOTA.progress(data.size(), data.size());
  grovaOtaHeldHeader = nullptr;
  if (!accepted && Update.aborts == before) {
    uint32_t entry;
    memcpy(&entry, data.data() + 4, sizeof(entry));
    std::cerr << "Expected IMAGE rejection for entry point 0x" << std::hex << entry << "\n";
  }
  assert(Update.aborts == before + !accepted && otaOutputsInhibited && otaFansStopped);
  if (accepted) {
    ArduinoOTA.finish();
  } else {
    ArduinoOTA.error(OTA_END_ERROR);
    assert(!strcmp(wifiOTA_lastError(), "IMAGE") && restMode_isEnabled());
    const auto evidence = wifiOTA_lastFailedTransfer();
    assert(evidence.totalBytes == data.size() && evidence.writtenBytes == data.size());
  }
}

int main(int argc, char** argv) {
  assert(argc >= 3);
  wifiOTA_begin();
  restMode_begin();
  assert(wifiOTA_submit("local-test", "password"));
  wifiOTA_loop();
  WiFi.link = WL_CONNECTED;
  wifiOTA_loop();
  now += 2000;
  wifiOTA_loop();
  now += 5000;
  wifiOTA_loop();
  assert(wifiOTA_otaReady());

  auto valid = load(argv[1]);
  stage(valid, true);
  stage(valid, false, false);
  stage(valid, false, true, 1);
  for (size_t i : {size_t(4), size_t(200), valid.size() - 65, valid.size() - 1}) {
    valid[i] ^= 1;
    stage(valid, false);
    valid[i] ^= 1;
  }
  stage({valid.begin(), valid.end() - 64}, false);
  for (int i = 2; i < argc; ++i) stage(load(argv[i]), false);
  assert(wifiOTA_otaFailureCount() == unsigned(7 + argc - 2));
  std::cout << "Signed OTA callback accepted the pinned image and rejected "
            << wifiOTA_otaFailureCount() << " unsafe transfers\n";
}
