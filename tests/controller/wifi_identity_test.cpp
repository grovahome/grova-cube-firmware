#include <Arduino.h>
#include <ArduinoOTA.h>
#include <Update.h>
#include <esp_ota_ops.h>
#include <fstream>
#include <iterator>
#include <Preferences.h>
#include <WiFi.h>

#include <cassert>
#include <iostream>

#include "modules/rest_mode.h"
#include "modules/wifi_ota.h"
#include "modules/station_address.h"
#include "controller/ota_channel.h"
#include "controller/ota_identity.h"
extern bool otaOutputsInhibited, otaFansStopped, otaBootBlocked;
extern unsigned otaCompletedTransfers;
char testLegacySsid[33] = "", testLegacyPassword[65] = "";
static unsigned long now = 0;
unsigned long millis() { return now; }

static void setEntry(uint32_t entry) { memcpy(fakeHeader + 4, &entry, sizeof(entry)); }

static void prepareStage(size_t bytes, size_t marker = 340, std::string version = "founder-dev.20261216.452") {
  auto& image = testOta::image;
  image.assign(bytes, 0xff);  // Updater still withholds the first 16 bytes.
  image.at(23) = 1;
  const uint32_t data = 0x3c000020, code = 0x40378000;
  memset(fakeHeader, 0, sizeof(fakeHeader));
  fakeHeader[0] = 0xe9;
  fakeHeader[1] = 2;
  fakeHeader[12] = 9;
  setEntry(code);
  const uint32_t first = 920;
  assert(bytes >= 1024 && bytes % 16 == 0);
  const uint32_t second = bytes - 1000;
  memcpy(image.data() + 24, &data, 4);
  memcpy(image.data() + 28, &first, 4);
  memcpy(image.data() + 952, &code, 4);
  memcpy(image.data() + 956, &second, 4);
  memset(image.data() + bytes - 40, 0, 7);
  memcpy(image.data() + 32, "\x32\x54\xcd\xab", 4);
  const auto record = "\x1eGROVA-FOUNDER-S3:" + version;
  assert(marker + record.size() < bytes);
  memcpy(image.data() + marker, record.c_str(), record.size() + 1);
  Update.announced = bytes;
}

static void prepareReinstall(const char* current) {
  prepareStage(1024, 795, current);
  testOta::installed = testOta::image;
  memcpy(testOta::installed.data(), fakeHeader, sizeof(fakeHeader));
}

static void checkStage(bool accepted) {
  const auto before = Update.aborts;
  const auto completions = otaCompletedTransfers;
  const auto size = testOta::image.size();
  Update.announced = size;
  ArduinoOTA.start();
  ArduinoOTA.progress(0, size);
  assert(Update.aborts == before);
  ArduinoOTA.progress(size, size);
  assert(Update.aborts == before + !accepted);
  if (accepted) {
    ArduinoOTA.finish();
  } else {
    ArduinoOTA.error(OTA_END_ERROR);
    assert(!strcmp(wifiOTA_lastError(), "IMAGE") && restMode_isEnabled());
    const auto evidence = wifiOTA_lastFailedTransfer();
    assert(evidence.totalBytes == size && evidence.writtenBytes == size);
  }
  assert(otaCompletedTransfers == completions + unsigned(accepted));
}

static void checkVisibleLayout() {
  auto& image = testOta::image;
  const auto put = [&](size_t offset, uint32_t value) { memcpy(image.data() + offset, &value, 4); };
  prepareStage(1024);
  for (unsigned pos : {0U, 12U, 13U}) {
    fakeHeader[pos] ^= 1;
    checkStage(false);
    fakeHeader[pos] ^= 1;
  }
  for (uint8_t count : {0, 1, 3, 17}) {
    fakeHeader[1] = count;
    checkStage(false);
  }
  fakeHeader[1] = 2;
  for (uint32_t entry : {0U, 0x3c000020U, 0x40377fffU, 0x40378018U, 0x42000020U}) {
    setEntry(entry);  // Empty, data, before code, just past code, unmapped code.
    checkStage(false);
  }
  setEntry(0x40378014);
  checkStage(true);
  for (const uint32_t address : {0U, 0x1000U, 0x3c000024U, 0x3fcfff00U, 0xfffffffcU}) {
    prepareStage(1024);
    put(24, address);
    checkStage(false);
    assert(otaOutputsInhibited && otaFansStopped);
  }
  prepareStage(1024);
  for (const uint32_t address : {0U, 0x3fc88000U, 0x403dfff0U, 0x420003c4U, 0xfffffff0U}) {
    put(952, address);
    checkStage(false);
  }
  put(952, 0x420003c0);  // IROM mapped at the payload's file offset.
  setEntry(0x420003c0);
  checkStage(true);
  put(24, 0x42000020);  // Separate bytes on an already mapped page.
  checkStage(false);
  put(952, 0x420103c0);
  setEntry(0x420103c0);
  checkStage(true);
  put(24, 0x3fc88000);
  put(952, 0x40378000 + 920);
  setEntry(0x40378000 + 920);
  checkStage(true);
  put(952, 0x40378000 + 916);  // Four bytes shared with DRAM.
  checkStage(false);
  put(24, 0x40377ffc);  // Cross into shared IRAM from below.
  setEntry(0x40377ffc);
  put(952, 0x3fc88000);
  checkStage(false);
  put(952, 0x40378000);
  checkStage(false);
  prepareStage(1024);
  for (uint32_t size : {0U, 23U, 32U, 0xfffffffcU}) {
    put(956, size);
    checkStage(false);
  }
  put(956, 24);
  image[990] = 1;
  checkStage(false);
  image[990] = 0;
  memset(image.data() + 992, 0, 32);
  checkStage(false);
  image.back() = 1;
  checkStage(true);
  image.pop_back();
  checkStage(false);
  // A tiny final code segment can start within the checksum block.
  prepareStage(1024);
  put(28, 944);
  put(976, 0x40378000);
  put(980, 4);
  memset(image.data() + 988, 0, 3);
  checkStage(true);

  for (uint32_t count : {16U, 17U}) {
    prepareStage(1536);
    fakeHeader[1] = count;
    size_t cursor = 952;
    constexpr size_t footer = 1536 - 32;
    for (unsigned index = 2; index < count; ++index) {
      put(cursor, 0);
      put(cursor + 4, 4);
      put(cursor + 8, 0);
      cursor += 12;
    }
    put(cursor, 0x40378000);
    put(cursor + 4, uint32_t(footer - cursor - 16));
    checkStage(count == 16);
    image[960] = 1;  // Corrupt alignment payload.
    checkStage(false);
  }
  prepareStage(1536);
  fakeHeader[1] = 3;
  put(952, 0);
  put(956, 260);
  memset(image.data() + 960, 0, 260);
  put(1220, 0x40378000);
  put(1224, 268);
  testOta::reads = 0;
  checkStage(true);
  const auto reads = testOta::reads;
  for (unsigned fault = 1; fault <= reads; ++fault) {
    testOta::reads = 0;
    testOta::failRead = fault;
    checkStage(false);
  }
  testOta::failRead = 0;
  checkStage(true);
  std::cout << "S3 staged load layout, shared RAM, flash pages, padding and " << reads << " read faults passed\n";
}

static void checkStagedImages(int argc, char** argv) {
  for (const unsigned announced : {0U, 1U, 320U, 0x640001U, UINT32_MAX, 1024U}) {
    const auto before = Update.aborts;
    Update.announced = announced == 1024 ? 1025 : announced;
    ArduinoOTA.start();
    ArduinoOTA.progress(0, announced);
    assert(Update.aborts == before + 1);
    ArduinoOTA.error(OTA_END_ERROR);
    assert(!strcmp(wifiOTA_lastError(), "IMAGE") && !wifiOTA_lastFailedTransfer().totalBytes);
  }
  // The boundary between the two chunks falls at byte 800.
  for (unsigned delta = 0; delta <= 50; ++delta) {
    prepareStage(1024, 800 - delta, "founder-dev.20261216.9999999999");
    checkStage(true);
  }
  for (const auto& version : std::vector<std::string>{"", ".start", "_", "-bad", "a/b", "two words", std::string(32, 'a')}) {
    prepareStage(1024, 795, version);
    checkStage(false);
  }
  prepareStage(1024, 928, "abcdef");  // Record crosses the first segment boundary.
  checkStage(false);
  prepareStage(1024, 952);
  checkStage(false);
  prepareStage(1024, 288);
  checkStage(true);
  auto& image = testOta::image;
  image[287] = 0x1e;
  checkStage(true);
  memcpy(image.data() + 798, image.data() + 288, 26);
  checkStage(false);
  for (unsigned offset : {23U, 28U, 31U, 32U, 340U, 352U}) {
    prepareStage(1024);
    image[offset] ^= 1;
    checkStage(false);
  }
  checkVisibleLayout();
  prepareStage(1024);
  memset(image.data() + 176, 0, 32);
  checkStage(false);
  image[207] = 1;
  checkStage(true);
  const auto destination = testOta::slot;
  const auto rejectBeforeWrite = [&] {
    const auto before = Update.aborts, reads = testOta::reads;
    ArduinoOTA.start();
    ArduinoOTA.progress(0, image.size());
    assert(Update.aborts == before + 1 && testOta::reads == reads);
    ArduinoOTA.error(OTA_END_ERROR);
    assert(!strcmp(wifiOTA_lastError(), "IMAGE") && restMode_isEnabled());
    assert(!wifiOTA_lastFailedTransfer().totalBytes && otaOutputsInhibited && otaFansStopped);
    testOta::slot = destination;
  };
  testOta::slot = testOta::active;
  rejectBeforeWrite();
  testOta::available = false;
  rejectBeforeWrite();
  testOta::available = true;
  testOta::slot.subtype = 0;
  rejectBeforeWrite();
  testOta::slot.type = 1;
  rejectBeforeWrite();
  testOta::slot.encrypted = true;
  rejectBeforeWrite();
  testOta::slot.size = 1023;
  rejectBeforeWrite();
  prepareStage(8192);
  testOta::slot.size = 4096;
  rejectBeforeWrite();
  prepareStage(1024);
  for (auto address : {0x640000U, 0x650004U, 0xff0000U, 0xffff0000U}) {
    testOta::slot.address = address;
    rejectBeforeWrite();
  }
  std::swap(testOta::active, testOta::slot);
  checkStage(true);
  std::swap(testOta::active, testOta::slot);
  testOta::active.address = 0;
  rejectBeforeWrite();
  testOta::active.address = 0x10000;
  const auto aborts = Update.aborts, reads = testOta::reads;
  ArduinoOTA.start();
  ArduinoOTA.progress(0, image.size());
  testOta::slot.address += 0x10000;
  ArduinoOTA.progress(image.size(), image.size());
  assert(Update.aborts == aborts + 1 && testOta::reads == reads);
  ArduinoOTA.error(OTA_END_ERROR);
  assert(!strcmp(wifiOTA_lastError(), "IMAGE") && wifiOTA_lastFailedTransfer().writtenBytes == image.size());
  testOta::slot = destination;
  Update.complete = false;
  checkStage(false);
  Update.complete = true;
  checkStage(true);
  prepareReinstall(GROVA_FIRMWARE_VERSION);
  checkStage(false);  // Missing verified digest.
  const std::string digest(64, 'f');
  testOta::digest = digest.c_str();
  checkStage(true);
  image[400] ^= 1;
  checkStage(false);
  assert(otaOutputsInhibited && otaFansStopped);
  image[400] ^= 1;
  checkStage(true);
  testOta::digest = "";
  for (int i = 1; i < argc; ++i) {
    std::ifstream file(argv[i], std::ios::binary);
    assert(file);
    image.assign(std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>());
    assert(image.size() > 1024);
    memcpy(fakeHeader, image.data(), sizeof(fakeHeader));
    memset(image.data(), 0xff, 16);
    testOta::reads = 0;
    checkStage(true);
    std::cout << "Staged application accepted: " << image.size() << " bytes, " << testOta::reads << " reads\n";
    memset(image.data() + 176, 0, 32);
    checkStage(false);
  }
  std::cout << "Founder OTA: version boundaries, descriptors, slots, read failures and retry passed\n";
}

static void checkStaticAddresses() {
  using namespace stationIpv4;
  Settings saved{};
  assert(parseSettings("192.168.1.19", "192.168.1.1", "255.255.255.0", "192.168.1.1", saved));
  assert(saved.address == 0xc0a80113 && saved.gateway == 0xc0a80101 && saved.mask == 0xffffff00);
  const auto prior = saved;
  for (const auto* text : {"", ".", ".0.0.1", "a.b.c.d", "1", "1.2.3", "1.2.3.", "1.2.3.4.", "1.2..4",
                           "1.2.3.4/24", "1.02.3.4", "0xA.0.0.1", " 10.0.0.1", "10.0.0.1 ", "10.0.0.-1",
                           "256.0.0.1", "10.0.0.256", "10.0.0.4294967297", "10.0.0.1\n"}) {
    uint32_t value = 42;
    assert(!parse(text, value) && value == 42);
  }
  for (unsigned prefix = 0; prefix <= 32; ++prefix) {
    const uint32_t mask = prefix ? UINT32_MAX << (32 - prefix) : 0;
    assert(valid({0x0a000002, 0x0a000001, mask, 0x08080808}) == (prefix >= 8 && prefix <= 30));
    assert(valid({0xac100002, 0xac100001, mask, 0xac100001}) == (prefix >= 12 && prefix <= 30));
    for (unsigned gap = 1; gap < prefix; ++gap)
      assert(!valid({0x0a000002, 0x0a000001, mask & ~(UINT32_C(1) << (32 - gap)), 0x08080808}));
  }
  for (const auto* ip : {"192.168.1.0", "192.168.1.255", "192.168.1.1", "192.168.2.2",
                         "127.0.0.1", "169.254.0.1", "0.0.0.0", "224.0.0.1", "255.255.255.255"})
    assert(!parseSettings(ip, "192.168.1.1", "255.255.255.0", "192.168.1.1", saved));
  for (const auto* gw : {"192.168.1.0", "192.168.1.255", "192.168.1.19", "192.168.2.1"})
    assert(!parseSettings("192.168.1.19", gw, "255.255.255.0", "1.1.1.1", saved));
  for (const auto* dns : {"192.168.1.0", "192.168.1.19", "192.168.1.255", "192.168.4.2", "169.254.0.1",
                          "127.0.0.1", "0.0.0.0", "224.0.0.1", "255.255.255.255"})
    assert(!parseSettings("192.168.1.19", "192.168.1.1", "255.255.255.0", dns, saved));
  assert(!parseSettings("192.168.4.20", "192.168.4.1", "255.255.255.0", "1.1.1.1", saved));
  assert(!parseSettings("192.168.5.20", "192.168.5.1", "255.255.254.0", "1.1.1.1", saved));
  assert(!parseSettings("172.32.1.20", "172.32.1.1", "255.255.255.0", "1.1.1.1", saved));
  assert(!memcmp(&prior, &saved, sizeof(saved)));
  std::cout << "Station IPv4: strict decimal input, 33 prefixes, 496 mask gaps and private subnet checks passed\n";
}

static void checkStationTrial() {
  using namespace stationIpv4;
  Preferences storage;
  assert(storage.begin("grova-wifi", false));
  const Settings validIp{0xc0a8011e, 0xc0a80101, 0xffffff00, 0x08080808};
  constexpr uint32_t credentials = 555, start = UINT32_MAX - 1500;
  const auto name = "grova-wifi/station-ipv4";
  const auto before = testNvs::writeAttempts;
  Station station;
  station.load(storage, credentials);
  assert(station.storageOk && !station.fixed() && station.associate(false) && !WiFi.configCalls);
  WiFi.link = WL_CONNECTED;
  assert(!station.start({}, start) && station.start(validIp, start));
  assert(!station.start(validIp, start));
  const std::string first = station.trialId();
  assert(first.size() == 16);
  assert(station.remainingSeconds(start) == 120 && station.remainingSeconds(start + 999) == 120);
  assert(station.remainingSeconds(start + 119999) == 1 && station.remainingSeconds(start + 120000) == 0);
  assert(!station.service(start + 999, true) && !WiFi.configCalls);
  assert(!station.service(start + 1000, true) && WiFi.configCalls == 1);
  assert(WiFi.stationIp == validIp.address && WiFi.gateway == validIp.gateway &&
         WiFi.mask == validIp.mask && WiFi.dns == validIp.dns);
  assert(!station.canConfirm(start + 2999) && station.canConfirm(start + 3000));
  WiFi.gotIp = false;
  assert(!station.service(start + 3010, true) && !station.canConfirm(start + 3010));
  WiFi.gotIp = true;
  assert(!station.service(start + 3500, true) && !station.canConfirm(start + 5499));
  assert(station.canConfirm(start + 119999));
  assert(!station.canConfirm(start + 120000) && station.service(start + 120000, true));
  assert(!station.confirm(storage, credentials, first.c_str(), start + 120000));
  station.cancel();
  assert(station.associate(false) && WiFi.stationIp == 1);
  Station boot;
  boot.load(storage, credentials);
  assert(!boot.fixed() && !boot.testing() && !boot.confirm(storage, credentials, first.c_str(), 9999));
  assert(boot.start(validIp, 0) && !boot.service(1000, true));
  const std::string second = boot.trialId();
  assert(first != second && !boot.confirm(storage, credentials, first.c_str(), 3000));
  assert(!boot.confirm(storage, credentials, second.c_str(), 2999));
  assert(testNvs::writeAttempts == before && !testNvs::data.count(name));
  testNvs::failKey = name;
  assert(!boot.confirm(storage, credentials, second.c_str(), 3000) && !boot.fixed());
  testNvs::failKey.clear();
  assert(boot.confirm(storage, credentials, second.c_str(), 3010) && boot.fixed() && !boot.testing());
  assert(!boot.confirm(storage, credentials, second.c_str(), 3020));
  const auto checked = testNvs::data.at(name);
  Station restored;
  restored.load(storage, credentials);
  assert(restored.storageOk && restored.fixed() && restored.associate(false) && WiFi.stationIp == validIp.address);
  assert(restored.associate(true) && WiFi.stationIp == 1);
  assert(restored.associate(false) && WiFi.stationIp == validIp.address);
  assert(restored.start(validIp, 1) && restored.service(1001, false));
  restored.cancel();
  WiFi.rejectConfig = true;
  assert(restored.start(validIp, 2) && restored.service(1002, true));
  restored.cancel();
  WiFi.rejectConfig = false;
  restored.load(storage, credentials + 1);
  assert(!restored.fixed() && restored.storageOk);
  assert(checked.size() == 28);
  for (auto& byte : testNvs::data.at(name)) {
    byte ^= 1;
    restored.load(storage, credentials);
    assert(!restored.fixed() && !restored.storageOk);
    byte ^= 1;
  }
  testNvs::failReadKey = name;
  restored.load(storage, credentials);
  assert(!restored.fixed() && !restored.storageOk && testNvs::data.at(name) == checked);
  testNvs::failReadKey.clear();
  restored.load(storage, credentials);
  assert(restored.retire(storage, credentials) && !restored.fixed());
  restored.load(storage, credentials);
  assert(restored.storageOk && !restored.fixed());
  testNvs::data.erase(name);
  WiFi = {};
  std::cout << "Station address: expiry across rollover, link loss, confirmation, 28 damaged bytes and DHCP fallback passed\n";
}

// Two independent stores with a shared prefix and matching first MAC
// octets. The operator reaches one Core by address to recover its name.
static void checkNameRecovery() {
  const auto common = testNvs::data;
  const auto boot = [](uint64_t mac, uint32_t ip) {
    ESP.mac = mac;
    WiFi = {};
    ArduinoOTA = {};
    wifiOTA_begin();
    WiFi.stationIp = ip;
    WiFi.link = WL_CONNECTED;
    wifiOTA_loop();
    assert(wifiOTA_otaReady() && wifiOTA_hostnameSettingsOk() && !wifiOTA_setupActive());
    assert(ArduinoOTA.hostname == wifiOTA_hostname());
    return ArduinoOTA.hostname;
  };
  constexpr uint64_t macA = 0x112233AABBCCULL, macB = 0x445566AABBCCULL;
  assert(restMode_setEnabled(true, false));
  boot(macA, 1);
  assert(wifiOTA_saveHostnamePrefix("rack"));
  const auto a = testNvs::data;
  const auto nameA = boot(macA, 1);
  const std::string idA = wifiOTA_setupSSID();
  testNvs::data = common;
  boot(macB, 3);
  assert(wifiOTA_saveHostnamePrefix("rack"));
  const auto b = testNvs::data;
  const auto nameB = boot(macB, 3);
  assert(nameA == "rack-CCBBAA332211" && nameB == "rack-CCBBAA665544");
  assert(!strcmp(wifiOTA_getIP(), "192.168.1.98"));
  testNvs::data = a;
  assert(boot(macA, 1) == nameA && !strcmp(wifiOTA_getIP(), "192.168.1.97"));
  assert(restMode_setEnabled(false, false));
  assert(!wifiOTA_saveHostnamePrefix("shelf") && testNvs::data == a);
  assert(restMode_setEnabled(true, false));
  testNvs::failKey = "grova-wifi/ota-prefix";
  assert(!wifiOTA_saveHostnamePrefix("shelf") && testNvs::data == a);
  testNvs::failKey.clear();
  assert(wifiOTA_saveHostnamePrefix("shelf") && nameA == wifiOTA_hostname() && ArduinoOTA.hostname == nameA);
  auto changed = testNvs::data;
  changed["grova-wifi/ota-prefix"] = a.at("grova-wifi/ota-prefix");
  assert(changed == a);
  assert(boot(macA, 1) == "shelf-CCBBAA332211" && idA == wifiOTA_setupSSID());
  assert(!strcmp(wifiOTA_getIP(), "192.168.1.97"));
  testNvs::data = b;
  assert(boot(macB, 3) == nameB && testNvs::data == b && idA != wifiOTA_setupSSID());
  std::cout << "Founder LAN identity: two equal prefixes, independent recovery, stable Core IDs and addresses passed\n";
}

// Read a local byte array only. The capability must follow this exact
// version record, even at the boundary between two scan blocks.
static void checkPlanCapability(int argc, char** argv) {
  founderOta::ChannelSelection choice;
  auto& image = testOta::image;
  bool failTagRead = false;
  auto read = [&](size_t offset, uint8_t* out, size_t count) {
    if (failTagRead && count == sizeof(GROVA_PLAN_LEDGER_TAG)) return false;
    return esp_partition_read(&testOta::slot, offset, out, count) == ESP_OK;
  };
  const auto accepts = [&](bool required) {
    return founderOta::stagedRelease(image.size(), fakeHeader, read, read, choice, "v1.0.0", nullptr, required);
  };
  constexpr char identity[] = "\x1eGROVA-FOUNDER-S3:v1.1.0";
  for (size_t next : {400U, 795U, 800U, 805U}) {
    prepareStage(1024, next - sizeof(identity), "v1.1.0");
    assert(accepts(false) && !accepts(true));
    memcpy(image.data() + 870, GROVA_PLAN_LEDGER_TAG, sizeof(GROVA_PLAN_LEDGER_TAG));
    assert(!accepts(true));
    memcpy(image.data() + next, GROVA_PLAN_LEDGER_TAG, sizeof(GROVA_PLAN_LEDGER_TAG));
    assert(accepts(true));
    failTagRead = true;
    assert(!accepts(true));
    failTagRead = false;
    for (size_t i = 0; i < sizeof(GROVA_PLAN_LEDGER_TAG); ++i) {
      image[next + i] ^= 1;
      assert(!accepts(true));
      image[next + i] ^= 1;
    }
  }
  prepareStage(1024, 947 - sizeof(identity), "v1.1.0");
  memcpy(image.data() + 947, GROVA_PLAN_LEDGER_TAG, sizeof(GROVA_PLAN_LEDGER_TAG));
  assert(!accepts(true));  // Would extend beyond the first segment.
  for (int i = 2; i < argc; ++i) {
    std::ifstream file(argv[i], std::ios::binary);
    assert(file);
    image.assign(std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>());
    char label[32];
    assert(founderOta::stagedIdentity(image.size(), image.data(), read, label, true));
  }
  std::cout << "Pump journal capability and segment bounds passed\n";
}

// Read only the candidate partition. This test does not invoke ArduinoOTA.
static void checkReinstall(int argc, char** argv) {
  founderOta::ChannelSelection choice;
  auto& image = testOta::image;
  auto& original = testOta::installed;
  size_t badOffset = SIZE_MAX, badStaged = SIZE_MAX;
  auto installed = [&](size_t offset, uint8_t* out, size_t count) {
    if (offset == badOffset || offset > original.size() || count > original.size() - offset) return false;
    memcpy(out, original.data() + offset, count);
    return true;
  };
  bool readable = true;
  auto read = [&](size_t offset, uint8_t* out, size_t count) {
    if (offset == badStaged) return false;
    if (!readable && offset == image.size() - 32) return false;
    return esp_partition_read(&testOta::slot, offset, out, count) == ESP_OK;
  };
  auto accepts = [&](const char* current, const char* digest) {
    return founderOta::stagedRelease(image.size(), fakeHeader, read, installed, choice, current, digest);
  };
  for (const char* current : {"v1.10.0", "founder-dev.20261216.452"}) {
    prepareReinstall(current);
    std::string digest(64, 'f');
    assert(accepts(current, digest.c_str()));
    testOta::image[400] ^= 1;
    assert(!accepts(current, digest.c_str()));
    testOta::image[400] ^= 1;
    for (size_t position : {16U, 271U, 272U, 951U, 960U, 991U}) {
      image[position] ^= 1;
      assert(!accepts(current, digest.c_str()));
      image[position] ^= 1;
    }
    for (size_t position : {0U, 24U, 952U, 272U, 784U}) {
      badOffset = position;
      assert(!accepts(current, digest.c_str()));
    }
    badOffset = SIZE_MAX;
    badStaged = 784;
    assert(!accepts(current, digest.c_str()));
    badStaged = SIZE_MAX;
    for (uint8_t count : {0, 1, 17}) {
      original[1] = count;
      assert(!accepts(current, digest.c_str()));
    }
    original[1] = 2;
    for (uint32_t length : {1U, 32U, UINT32_MAX - 3}) {
      memcpy(original.data() + 956, &length, sizeof(length));
      assert(!founderOta::installedLengthMatches(image.size(), fakeHeader, installed));
    }
    prepareReinstall(current);
    image.resize(1040, 0xff);
    original.resize(1040, 0xff);
    assert(!accepts(current, digest.c_str()));
    image.resize(1008);
    assert(!accepts(current, digest.c_str()));
    image.resize(1024, 0xff);
    assert(accepts(current, digest.c_str()));
    assert(!accepts(current, "") && !accepts(current, nullptr));
    for (size_t i = 0; i < 32; ++i) {
      testOta::image[image.size() - 32 + i] ^= 1;
      assert(!accepts(current, digest.c_str()));
      testOta::image[image.size() - 32 + i] ^= 1;
    }
    readable = false;
    assert(!accepts(current, digest.c_str()));
    assert(!accepts(current[0] == 'v' ? "v1.9.9" : "founder-dev.20261216.451", ""));
    readable = true;
    assert(accepts(current[0] == 'v' ? "v1.9.9" : "founder-dev.20261216.451", ""));
    memset(testOta::image.data() + image.size() - 32, 0, 32);
    assert(!accepts(current, std::string(64, '0').c_str()));
  }
  assert(!choice.accepts("v1.010.0", "v1.10.0"));
  assert(!choice.accepts("founder-dev.20261216.0452", "founder-dev.20261216.452"));
  for (int i = 2; i < argc; ++i) {
    std::ifstream file(argv[i], std::ios::binary);
    assert(file);
    testOta::image.assign(std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>());
    char label[32];
    assert(founderOta::stagedIdentity(image.size(), image.data(), read, label));
    original = image;
    memcpy(fakeHeader, original.data(), sizeof(fakeHeader));
    memset(image.data(), 0xff, 16);
    std::string digest;
    for (size_t j = image.size() - 32; j < image.size(); ++j) {
      char pair[3];
      snprintf(pair, sizeof(pair), "%02x", unsigned(image[j]));
      digest += pair;
    }
    assert(accepts(label, digest.c_str()));
    for (auto& byte : fakeHeader) {
      byte ^= 1;
      assert(!accepts(label, digest.c_str()));
      byte ^= 1;
    }
    assert(accepts(label, digest.c_str()));
    image[image.size() - 33] ^= 1;
    assert(!accepts(label, digest.c_str()));
    image[image.size() - 33] ^= 1;
    testOta::image.back() ^= 1;
    assert(!accepts(label, digest.c_str()));
  }
  std::cout << "Stable and Beta reinstall identity passed, binaries checked: " << argc - 2 << "\n";
}

static void checkChannelSelection() {
  constexpr char stable[] = "v1.10.0", beta[] = "founder-dev.20261216.452";
  founderOta::ChannelSelection choice;
  assert(choice.accepts(stable, stable) && choice.accepts(stable, "v2.0.0"));
  assert(!choice.accepts(stable, "v1.9.99999"));
  assert(!choice.accepts(stable, beta) && !choice.accepts(beta, stable));
  assert(choice.accepts(beta, beta) && choice.accepts(beta, "founder-dev.20261217.0"));
  assert(!choice.accepts(beta, "founder-dev.20261215.9999999999"));
  assert(!choice.accepts(beta, "founder-dev.20261216.451"));
  assert(choice.accepts("founder-dev.20000229.1", "founder-dev.20240229.9999999999"));
  for (const char* invalid : {"", "v1.0", "v1.0.0b", "v000001.0.0", "v1..0", "v1.0.-1",
                              "founder-dev.19000229.1", "founder-dev.20261232.1", "founder-dev.00000101.1",
                              "founder-dev.20260101.10000000000", "founder-dev.20260001.2", "test"}) {
    assert(!choice.accepts(stable, invalid) && !choice.accepts(invalid, beta));
    assert(!choice.select(stable, invalid, 0) && !choice.select(beta, invalid, 0));
  }
  assert(choice.select(stable, beta, 0));
  assert(!choice.select(stable, "invalid", 0) && !choice.pending());
  assert(choice.select(stable, beta, 0));
  assert(!choice.accepts(stable, beta));  // No transfer start yet.
  choice.start();
  assert(choice.accepts(stable, beta) && !choice.accepts(stable, "founder-dev.20261216.453"));
  assert(!choice.accepts(stable, stable));
  choice.start();
  assert(!choice.accepts(stable, beta));

  // The network and inactive slot below are the host adapters.
  strcpy(testLegacySsid, "fixture");
  strcpy(testLegacyPassword, "test-only");
  restMode_begin();
  wifiOTA_begin();
  assert(!wifiOTA_selectChannelRelease(stable));
  WiFi.link = WL_CONNECTED;
  wifiOTA_loop();
  assert(wifiOTA_otaReady() && !wifiOTA_selectChannelRelease(stable));
  assert(restMode_setEnabled(true, true));
  const auto saved = testNvs::data;
  auto transfer = [](const char* version, bool accepted) {
    prepareStage(1024, 795, version);
    checkStage(accepted);
    assert(restMode_isEnabled() && otaOutputsInhibited && otaFansStopped);
    otaOutputsInhibited = otaFansStopped = false;  // Start the next independent host scenario.
  };
  transfer(stable, false);
  assert(!wifiOTA_selectChannelRelease(beta));
  now = UINT32_MAX - 1000;
  assert(wifiOTA_selectChannelRelease(stable));
  now += 119999;
  transfer(stable, true);
  transfer(stable, false);
  assert(wifiOTA_selectChannelRelease(stable));
  now += 120000;
  transfer(stable, false);
  assert(wifiOTA_selectChannelRelease(stable));
  transfer("v1.10.1", false);
  transfer(stable, false);
  assert(wifiOTA_selectChannelRelease(stable));
  wifiOTA_cancelChannelSelection();
  transfer(stable, false);
  assert(wifiOTA_selectChannelRelease(stable));
  ArduinoOTA.error(OTA_BEGIN_ERROR);
  transfer(stable, false);
  assert(wifiOTA_selectChannelRelease(stable));
  assert(restMode_setEnabled(false, false));
  wifiOTA_loop();
  assert(restMode_setEnabled(true, false));
  transfer(stable, false);
  assert(wifiOTA_selectChannelRelease(stable));
  WiFi.link = 0;
  wifiOTA_loop();
  WiFi.link = WL_CONNECTED;
  wifiOTA_loop();
  transfer(stable, false);
  grovaOtaHeldHeader = nullptr;
  transfer(beta, false);
  grovaOtaHeldHeader = fakeHeader;
  transfer(beta, true);
  assert(testNvs::data == saved);
  std::cout << "Founder OTA channels: version order, one-time USB selection and cancellation passed\n";
}

int main(int argc, char** argv) {
#ifdef GROVA_PAIRED_ACCESS
  if (argc == 2 && !strcmp(argv[1], "--paired-access")) {
    strcpy(testLegacySsid, "fixture");
    strcpy(testLegacyPassword, "test-only");
    restMode_begin();
    wifiOTA_begin();
    WiFi.link = WL_CONNECTED;
    for (unsigned minute = 0; minute < 3; ++minute) {
      WiFi.stationIp = minute + 1;
      wifiOTA_loop();
      assert(wifiOTA_isConnected() && !wifiOTA_setupActive() && !wifiOTA_otaReady());
      assert(!ArduinoOTA.begins && !ArduinoOTA.handles && !ArduinoOTA.start);
      now += 60000;
    }
    std::cout << "Paired Wi-Fi station remained online with ArduinoOTA disabled\n";
    return 0;
  }
#endif
  if (argc >= 2 && !strcmp(argv[1], "--staged")) {
    strcpy(testLegacySsid, "fixture");
    strcpy(testLegacyPassword, "test-only");
    restMode_begin();
    wifiOTA_begin();
    WiFi.link = WL_CONNECTED;
    wifiOTA_loop();
    assert(wifiOTA_otaReady() && restMode_setEnabled(true, true));
    checkStagedImages(argc - 1, argv + 1);
    return 0;
  }
  if (argc >= 2 && !strcmp(argv[1], "--plan-capability")) {
    checkPlanCapability(argc, argv);
    return 0;
  }
  if (argc >= 2 && !strcmp(argv[1], "--reinstall")) {
    checkReinstall(argc, argv);
    return 0;
  }
  if (argc == 2 && !strcmp(argv[1], "--channels")) {
    checkChannelSelection();
    return 0;
  }
  checkStationTrial();
  checkStaticAddresses();
  ESP.mac = 0x112233AABBCCULL;
  wifiOTA_begin();
  assert(!WiFi.modemSleep);
  restMode_begin();
  assert(!wifiOTA_otaReady());
  assert(wifiOTA_signalStrengthDbm() == 0);
  assert(strlen(wifiOTA_setupPassword()) == 8);
  std::string first = wifiOTA_setupSSID();
  assert(first == "GROVA-CCBBAA332211");
  ESP.mac = 0x445566AABBCCULL;
  wifiOTA_begin();
  std::string second = wifiOTA_setupSSID();
  assert(second == "GROVA-CCBBAA665544" && second != first);
  assert(wifiOTA_submit("hidden-home", "password"));
  wifiOTA_loop();
  WiFi.link = WL_CONNECTED;
  wifiOTA_loop();
  const auto trialWrites = testNvs::writeAttempts;
  now += 1999;
  WiFi.stationIp = 3;
  wifiOTA_loop();
  now += 1999;
  wifiOTA_loop();
  assert(wifiOTA_requiresSetup() && wifiOTA_isTesting());
  assert(testNvs::writeAttempts == trialWrites && !wifiOTA_otaReady());
  ++now;
  wifiOTA_loop();
  assert(!wifiOTA_requiresSetup() && !strcmp(wifiOTA_getIP(), "192.168.1.98"));
  WiFi.stationIp = 1;
  wifiOTA_loop();
  assert(!wifiOTA_otaReady() && !strcmp(wifiOTA_getIP(), "192.168.1.97"));
  assert(!wifiOTA_otaReady() && ArduinoOTA.begins == 0 && ArduinoOTA.handles == 0);
  WiFi.stationRssi = -62;
  assert(wifiOTA_signalStrengthDbm() == -62);
  WiFi.gotIp = false;
  assert(wifiOTA_signalStrengthDbm() == 0);
  WiFi.gotIp = true;
  WiFi.stationRssi = 0;
  assert(wifiOTA_signalStrengthDbm() == 0);
  assert(wifiOTA_setupCloseDelayMs() == 5000);
  assert(wifiOTA_setupActive());
  now += 4999; wifiOTA_loop(); assert(wifiOTA_setupActive());
  WiFi.stationModeFails = true;
  now += 1; wifiOTA_loop();
  assert(wifiOTA_setupActive() && !wifiOTA_otaReady() && ArduinoOTA.begins == 0);
  WiFi.stationModeFails = false;
  now += 4999;
  wifiOTA_loop();
  assert(wifiOTA_setupActive() && !wifiOTA_otaReady());
  ++now;
  otaBootBlocked = true;
  wifiOTA_loop();
  assert(wifiOTA_isConnected() && !wifiOTA_setupActive() && !wifiOTA_otaReady());
  assert(!ArduinoOTA.begins && !ArduinoOTA.handles && !ArduinoOTA.start);
  otaBootBlocked = false;
  wifiOTA_loop();
  assert(!wifiOTA_setupActive() && wifiOTA_otaReady() && ArduinoOTA.begins == 1 && ArduinoOTA.handles == 1);
  assert(ArduinoOTA.hostname == second);
  assert(restMode_setEnabled(false, false));
  assert(ArduinoOTA.start && ArduinoOTA.error && !otaOutputsInhibited && !otaFansStopped);
  assert(wifiOTA_lastError() == nullptr && wifiOTA_otaFailureCount() == 0);
  ArduinoOTA.error(OTA_AUTH_ERROR);
  assert(!strcmp(wifiOTA_lastError(), "AUTH"));
  ArduinoOTA.error(OTA_BEGIN_ERROR);
  assert(!strcmp(wifiOTA_lastError(), "BEGIN"));
  assert(!otaOutputsInhibited && !otaFansStopped && !restMode_isEnabled());
  ArduinoOTA.start();
  assert(otaOutputsInhibited && otaFansStopped && restMode_isEnabled());
  assert(!strcmp(wifiOTA_lastError(), "BEGIN"));
  const auto saved = testNvs::data;
  static unsigned reports = 0, errors = 0, completed = 0;
  static OtaTransferProgress last = {};
  wifiOTA_setObserver([](OtaTransferEvent event, OtaTransferProgress progress) {
    last = progress;
    if (event == OtaTransferEvent::Progress) ++reports;
    else if (event == OtaTransferEvent::Failed) ++errors;
    else ++completed;
  });
  ArduinoOTA.progress(0, 20000);
  assert(reports == 1 && last.totalBytes == 20000 && !last.writtenBytes);
  assert(Serial.written.empty());
  ArduinoOTA.error(OTA_CONNECT_ERROR);
  assert(wifiOTA_lastFailedTransfer().totalBytes == 20000 && !wifiOTA_lastFailedTransfer().writtenBytes);
  assert(!strcmp(wifiOTA_lastError(), "CONNECT"));
  assert(errors == 1 && !completed && last.totalBytes == 20000);
  // ArduinoOTA falls through to Update.end() after client.connect() fails.
  ArduinoOTA.error(OTA_END_ERROR);
  assert(!strcmp(wifiOTA_lastError(), "CONNECT"));
  assert(wifiOTA_lastFailedTransfer().totalBytes == 20000 && !wifiOTA_lastFailedTransfer().writtenBytes);
  assert(wifiOTA_otaFailureCount() == 4 && errors == 1 && !completed);
  assert(otaOutputsInhibited && otaFansStopped && restMode_isEnabled() && testNvs::data == saved);
  ArduinoOTA.start();
  wifiOTA_setUsbProgress(true);
  Update.announced = 12345;
  ArduinoOTA.progress(0, 12345);
  ArduinoOTA.progress(1, 12345);
  ArduinoOTA.progress(12346, 12345);
  Serial.writeRoom = 0;
  ArduinoOTA.progress(1300, 12345);
  Serial.writeRoom = 64;
  Serial.open = false;
  ArduinoOTA.progress(2500, 12345);
  Serial.open = true;
  ArduinoOTA.progress(4096, 12345);
  assert(reports == 5 && last.writtenBytes == 4096 && last.totalBytes == 12345);
  assert(Serial.written == "OTA written 0/12345 bytes\nOTA written 4096/12345 bytes\n");
  ArduinoOTA.error(OTA_RECEIVE_ERROR);
  assert(wifiOTA_lastFailedTransfer().writtenBytes == 4096 && wifiOTA_lastFailedTransfer().totalBytes == 12345);
  assert(!strcmp(wifiOTA_lastError(), "RECEIVE"));
  ArduinoOTA.start();
  prepareStage(4320);
  ArduinoOTA.progress(4320, 4320);
  assert(Serial.written.find("OTA written 4320/4320 bytes\n") != std::string::npos);
  wifiOTA_setUsbProgress(false);
  Serial.written.clear();
  ArduinoOTA.error(OTA_END_ERROR);
  assert(wifiOTA_lastFailedTransfer().writtenBytes == 4320 && wifiOTA_lastFailedTransfer().totalBytes == 4320);
  assert(!strcmp(wifiOTA_lastError(), "END") && wifiOTA_otaFailureCount() == 6);
  ArduinoOTA.error(OTA_END_ERROR);
  assert(!strcmp(wifiOTA_lastError(), "END") && wifiOTA_otaFailureCount() == 7);
  assert(!wifiOTA_lastFailedTransfer().totalBytes);
  assert(errors == 4 && !completed);
  const bool errorsOnly = argc == 2 && !strcmp(argv[1], "--ota-errors");
  if (!errorsOnly) {
    ArduinoOTA.start();
    prepareStage(1024);
    ArduinoOTA.progress(1024, 1024);
    assert(reports == 7 && !completed && errors == 4);
    ArduinoOTA.finish();
    assert(completed == 1 && last.writtenBytes == 1024 && last.totalBytes == 1024);
  }
  wifiOTA_setObserver(nullptr);
  assert(Serial.written.empty());
  ArduinoOTA.error(OTA_AUTH_ERROR);
  assert(!wifiOTA_lastFailedTransfer().totalBytes);
  wifiOTA_loop();
  assert(otaOutputsInhibited && otaFansStopped && restMode_isEnabled());
  assert(testNvs::data == saved && wifiOTA_otaReady());
  assert(!Update.aborts && restMode_setEnabled(false, true));
  testNvs::failKey = "vgrow-rest/enabled";
  ArduinoOTA.start();
  assert(Update.aborts == 1 && restMode_isEnabled());
  ArduinoOTA.progress(0, 2000);
  ArduinoOTA.error(OTA_CONNECT_ERROR);
  assert(!strcmp(wifiOTA_lastError(), "PAUSE") && !wifiOTA_lastFailedTransfer().totalBytes);
  ArduinoOTA.error(OTA_END_ERROR);
  assert(!strcmp(wifiOTA_lastError(), "PAUSE") && !wifiOTA_lastFailedTransfer().totalBytes);
  testNvs::failKey.clear();
  ArduinoOTA.command = U_SPIFFS;
  ArduinoOTA.start();
  assert(Update.aborts == 2 && restMode_isEnabled());
  ArduinoOTA.progress(0, 2000);
  ArduinoOTA.error(OTA_END_ERROR);
  assert(!strcmp(wifiOTA_lastError(), "TARGET") && !wifiOTA_lastFailedTransfer().totalBytes);
  ArduinoOTA.command = U_FLASH;
  ArduinoOTA.start();
  ArduinoOTA.progress(40, 1000);
  ArduinoOTA.error(OTA_RECEIVE_ERROR);
  assert(Update.aborts == 2 && !strcmp(wifiOTA_lastError(), "RECEIVE"));
  assert(wifiOTA_lastFailedTransfer().writtenBytes == 40 && wifiOTA_lastFailedTransfer().totalBytes == 1000);
  if (errorsOnly) {
    std::cout << "Founder OTA: connection failure, interrupted retry, end errors and local refusals passed\n";
    return 0;
  }
  checkStagedImages(argc, argv);
  now += 3000;
  assert(wifiOTA_requestSetup());
  assert(wifiOTA_setupCloseDelayMs() == 60000);
  assert(wifiOTA_isConnected() && !wifiOTA_otaReady() && ArduinoOTA.ends == 1);
  const auto handled = ArduinoOTA.handles;
  wifiOTA_loop();
  now += 59999;
  wifiOTA_loop();
  assert(ArduinoOTA.begins == 1 && ArduinoOTA.handles == handled && !wifiOTA_otaReady());
  ++now;
  wifiOTA_loop();
  assert(ArduinoOTA.begins == 2 && ArduinoOTA.handles == handled + 1 && wifiOTA_otaReady());
  WiFi.link = 0;
  wifiOTA_loop();
  assert(!wifiOTA_otaReady() && ArduinoOTA.ends == 2);
  WiFi.link = WL_CONNECTED;
  wifiOTA_loop();
  assert(wifiOTA_otaReady() && ArduinoOTA.begins == 3);
  // The station can acquire another lease without a link-down event.
  const auto writesBeforeLease = testNvs::writeAttempts;
  const int joinsBeforeLease = WiFi.beginCalls;
  const auto beforeLease = ArduinoOTA.handles;
  for (int i = 0; i < 2; ++i) {
    WiFi.stationIp = i ? 1 : 3;
    assert(wifiOTA_isConnected() && !wifiOTA_otaReady());
    wifiOTA_loop();
    assert(wifiOTA_otaReady() && !wifiOTA_setupActive());
    assert(!strcmp(wifiOTA_getIP(), i ? "192.168.1.97" : "192.168.1.98"));
    assert(ArduinoOTA.hostname == second);
    for (int j = 0; j < 10; ++j) wifiOTA_loop();
    assert(ArduinoOTA.ends == 3 + i && ArduinoOTA.begins == 4 + i);
    assert(ArduinoOTA.handles == beforeLease + (i + 1) * 11);
  }
  assert(testNvs::writeAttempts == writesBeforeLease && WiFi.beginCalls == joinsBeforeLease);
  std::cout << "Founder DHCP: two changed leases, stable hostname and no extra join or storage write passed\n";
  // Association without a DHCP lease is still an outage on a commissioned board.
  const auto storedWifi = testNvs::data;
  assert(restMode_setEnabled(false, false));
  now = UINT32_MAX - 30000;
  WiFi.gotIp = false;
  wifiOTA_loop();
  const auto tick = [](uint32_t ms) { now = uint32_t(now + ms); wifiOTA_loop(); };
  tick(59999);
  assert(!wifiOTA_setupActive() && !wifiOTA_otaReady() && !restMode_isEnabled());
  tick(1);
  assert(wifiOTA_setupActive() && !wifiOTA_requiresSetup());
  tick(599999);
  assert(wifiOTA_setupActive());
  WiFi.stationModeFails = true;
  tick(1);
  assert(wifiOTA_setupActive() && !wifiOTA_otaReady());
  WiFi.stationModeFails = false;
  tick(9999);
  assert(wifiOTA_setupActive());
  tick(1);
  assert(!wifiOTA_setupActive() && WiFi.getMode() == WIFI_STA);
  const int attempts = WiFi.beginCalls;
  tick(24 * 60 * 60 * 1000);
  assert(!wifiOTA_setupActive() && !restMode_isEnabled() && WiFi.beginCalls > attempts);
  assert(WiFi.target == "hidden-home" && testNvs::data == storedWifi);
  assert(wifiOTA_requestSetup());  // A local request can reopen the window while offline.
  tick(0);
  tick(599999);
  assert(wifiOTA_submit("new-wlan", "wrong-password"));
  tick(0);
  tick(29999);
  assert(wifiOTA_setupActive() && wifiOTA_isTesting());
  tick(1);
  assert(!wifiOTA_setupActive() && !wifiOTA_isTesting() && WiFi.target == "hidden-home");
  assert(testNvs::data == storedWifi);
  WiFi.gotIp = true;
  tick(1);
  assert(wifiOTA_otaReady() && !wifiOTA_requiresSetup());
  WiFi.link = 0;
  tick(1);
  tick(60000);
  assert(wifiOTA_setupActive() && !restMode_isEnabled());
  wifiOTA_begin();
  assert(wifiOTA_lastError() == nullptr && wifiOTA_otaFailureCount() == 0);
  assert(restMode_setEnabled(true, false));
  const std::string original = wifiOTA_hostname();
  assert(!wifiOTA_saveHostnamePrefix("-rack") && !wifiOTA_saveHostnamePrefix("rack-"));
  assert(!wifiOTA_saveHostnamePrefix("rack.local") && !wifiOTA_saveHostnamePrefix("UPPER"));
  assert(!wifiOTA_saveHostnamePrefix("abcdefghijklmnopqrstuvwxy"));
  testNvs::failWrites = true;
  assert(!wifiOTA_saveHostnamePrefix("rack") && !*wifiOTA_savedHostnamePrefix());
  testNvs::failWrites = false;
  assert(wifiOTA_saveHostnamePrefix("rack-2") && original == wifiOTA_hostname());
  wifiOTA_begin();
  assert(!strcmp(wifiOTA_hostname(), "rack-2-CCBBAA665544") && second == wifiOTA_setupSSID());
  ESP.mac = 0x112233AABBCCULL;
  wifiOTA_begin();
  assert(!strcmp(wifiOTA_hostname(), "rack-2-CCBBAA332211"));
  assert(restMode_setEnabled(false, false) && !wifiOTA_saveHostnamePrefix("rack"));
  assert(restMode_setEnabled(true, false) && wifiOTA_saveHostnamePrefix(""));
  wifiOTA_begin();
  assert(wifiOTA_hostname() == first);
  auto& rec = testNvs::data["grova-wifi/ota-prefix"];
  rec = {'r','a','c','k',0};
  const auto legacy = rec;
  wifiOTA_begin();
  assert(rec == legacy && wifiOTA_hostnameSettingsOk() && !strcmp(wifiOTA_savedHostnamePrefix(),"rack"));
  assert(wifiOTA_saveHostnamePrefix("rack") && rec.size() > 25);
  const auto checked = rec;
  testNvs::missKeyOnce = "grova-wifi/ota-prefix";
  wifiOTA_begin();
  assert(rec == checked && !wifiOTA_hostnameSettingsOk() && wifiOTA_hostname() == first);
  wifiOTA_begin();
  assert(rec == checked && wifiOTA_hostnameSettingsOk() && !strcmp(wifiOTA_savedHostnamePrefix(), "rack"));
  ArduinoOTA = {};
  WiFi.link = WL_CONNECTED;
  wifiOTA_loop();
  assert(wifiOTA_otaReady() && ArduinoOTA.hostname == "rack-CCBBAA332211");
  const std::string prefixKey = "grova-wifi/ota-prefix";
  const auto advertised = ArduinoOTA.hostname;
  // A rejected write that leaves the old bytes intact preserves readiness.
  testNvs::failKey = prefixKey;
  assert(!wifiOTA_saveHostnamePrefix("row-a") && rec == checked && wifiOTA_hostnameSettingsOk());
  testNvs::failKey.clear();
  assert(!strcmp(wifiOTA_savedHostnamePrefix(), "rack"));
  for (int fault = 0; fault < 6; ++fault) {
    if (fault == 0) testNvs::failCommitKey = prefixKey;
    if (fault == 1) testNvs::failLengthKey = prefixKey;
    if (fault == 2) testNvs::failReadKey = prefixKey;
    if (fault >= 3) testNvs::afterWrite = [&](const std::string& name) {
      assert(name == prefixKey && rec.size() == checked.size());
      if (fault == 3) rec.pop_back();
      if (fault == 4) rec[4] ^= 1;
      if (fault == 5) rec = checked;
    };
    assert(!wifiOTA_saveHostnamePrefix("row-a"));
    assert(!wifiOTA_hostnameSettingsOk() && wifiOTA_storageReady());
    assert(!*wifiOTA_savedHostnamePrefix() && wifiOTA_hostname() == advertised && ArduinoOTA.hostname == advertised);
    testNvs::failCommitKey.clear();
    testNvs::failLengthKey.clear();
    testNvs::failReadKey.clear();
    testNvs::afterWrite = nullptr;
    // Retrying the previous label must repair flash even if RAM once held it.
    const auto attempts = testNvs::writeAttempts;
    assert(wifiOTA_saveHostnamePrefix("rack") && wifiOTA_hostnameSettingsOk() && rec == checked);
    assert(wifiOTA_saveHostnamePrefix("rack") && testNvs::writeAttempts == attempts + 1);
  }
  testNvs::failCommitKey = prefixKey;
  assert(!wifiOTA_saveHostnamePrefix("row-a") && !wifiOTA_hostnameSettingsOk());
  testNvs::failCommitKey.clear();
  wifiOTA_begin();
  assert(wifiOTA_hostnameSettingsOk() && !strcmp(wifiOTA_hostname(), "row-a-CCBBAA332211"));
  assert(wifiOTA_saveHostnamePrefix("rack") && rec == checked);
  std::cout << "Founder OTA prefix: six unconfirmed writes, retry and reboot recovery passed\n";
  rec[4] = 'b'; // A valid label with a mismatched stored checksum.
  const auto damaged = rec;
  wifiOTA_begin();
  assert(rec == damaged && !wifiOTA_hostnameSettingsOk() && wifiOTA_hostname() == first);
  testNvs::failWrites = true;
  assert(!wifiOTA_saveHostnamePrefix("") && !wifiOTA_hostnameSettingsOk() && rec == damaged);
  testNvs::failWrites = false;
  assert(wifiOTA_saveHostnamePrefix("") && wifiOTA_hostnameSettingsOk());
  rec = {'a', 0, 'b', 0};
  wifiOTA_begin();
  assert(wifiOTA_hostname() == first && wifiOTA_saveHostnamePrefix(""));
  assert(rec.size() == checked.size() && wifiOTA_hostnameSettingsOk());
  checkNameRecovery();
  std::cout << "Founder WLAN and OTA names stay unique for equal MAC manufacturer bytes\n";
}
