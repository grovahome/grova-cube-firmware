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

extern "C" size_t __wrap__ZN11UpdateClass5writeEPhj(UpdateClass*, uint8_t*, size_t);
extern "C" size_t __real__ZN11UpdateClass5writeEPhj(UpdateClass* self, uint8_t*, size_t size) {
  assert(self == &Update);
  return size;
}

static std::vector<uint8_t> load(const char* path) {
  std::ifstream source(path, std::ios::binary);
  assert(source);
  return {std::istreambuf_iterator<char>(source), {}};
}

static void stage(std::vector<uint8_t> data, bool accepted, size_t header = 16, unsigned failRead = 0) {
  testOta::reads = 0;
  testOta::failRead = failRead;
  testOta::image = data;
  memset(testOta::image.data(), 0xff, 16);  // Held back by Update.
  const unsigned before = Update.aborts;
  Update.announced = data.size();
  ArduinoOTA.start();
  ArduinoOTA.progress(0, data.size());
  assert(Update.aborts == before);
  // First TCP read smaller than the withheld header.
  if (header) {
    assert(__wrap__ZN11UpdateClass5writeEPhj(&Update, data.data(), 5) == 5);
    const size_t remaining = (header == 16 ? data.size() : header) - 5;
    assert(__wrap__ZN11UpdateClass5writeEPhj(&Update, data.data() + 5, remaining) == remaining);
  }
  ArduinoOTA.progress(data.size(), data.size());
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
  stage(valid, false, 0);  // Missing capture must not reuse the previous header.
  stage(valid, false, 15);
  stage(valid, false, 16, 1);
  for (size_t i : {size_t(4), size_t(200), valid.size() - 65, valid.size() - 1}) {
    valid[i] ^= 1;
    stage(valid, false);
    valid[i] ^= 1;
  }
  stage({valid.begin(), valid.end() - 64}, false);
  for (int i = 2; i < argc; ++i) stage(load(argv[i]), false);
  assert(wifiOTA_otaFailureCount() == unsigned(8 + argc - 2));
  std::cout << "Signed OTA callback accepted the pinned image and rejected "
            << wifiOTA_otaFailureCount() << " unsafe transfers\n";
}
