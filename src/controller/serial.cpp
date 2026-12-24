#include "controller/serial.h"

#include <Arduino.h>
#ifdef GROVA_PAIRED_ACCESS
#include <esp_system.h>
#include "controller/access_console.h"
#include "controller/https.h"
#endif
#ifdef GROVA_SIGNED_OTA
#include <esp_secure_boot.h>
#include <esp_flash_encrypt.h>
#endif
#include <WiFi.h>
#include <esp_partition.h>
#include <esp_spiffs.h>

#include "controller/app.h"
#include "controller/display.h"
#include "controller/history_checkpoint.h"
#include "controller/i2c_bus.h"
#include "controller/led.h"
#include "modules/rest_mode.h"
#include "modules/wifi_ota.h"
namespace founderSerial {
static char line[128];
static size_t length = 0;
static bool overflow = false, wasOpen = false;

class HistoryVolume {
 public:
  const char* open(char slot, bool writing) {
    founderHistory::checkpoint::PartitionCheck check;
    for (auto it = esp_partition_find(ESP_PARTITION_TYPE_ANY, ESP_PARTITION_SUBTYPE_ANY, nullptr);
         it; it = esp_partition_next(it)) {
      const auto* part = esp_partition_get(it);
      check.inspect(part->label, part->type, part->subtype, part->address, part->size, part->encrypted);
    }
    if (!check.ready()) return nullptr;
    const esp_vfs_spiffs_conf_t config{"/gh", "spiffs", 1, false};
    if (esp_vfs_spiffs_register(&config) != ESP_OK) return nullptr;
    mounted = true;
    size_t total = 0, used = 0;
    if (writing && (esp_spiffs_info("spiffs", &total, &used) != ESP_OK ||
                    !founderHistory::checkpoint::hasWriteReserve(total, used))) return nullptr;
    snprintf(path, sizeof(path), "/gh/grova-history-%c.dat", slot);
    return path;
  }
  ~HistoryVolume() {
    if (mounted) esp_vfs_spiffs_unregister("spiffs");
  }
 private:
  bool mounted = false;
  char path[32]{};
};
static void scanI2c() {
  if (!restMode_isEnabled()) {
    Serial.println("I2C scan requires Rest mode");
    return;
  }
  bool root[128] = {};
  for (int channel = -1; channel < 8; ++channel) {
    if (channel >= 0 && !founderBus::hasMux())
      break;
    founderBus::Scope bus(channel);
    if (!bus) {
      Serial.printf("I2C bus %d unavailable\n", channel);
      continue;
    }
    Serial.printf("I2C %s %d:\n", channel < 0 ? "root" : "mux", channel);
    for (unsigned address = 8; address < 120; ++address) {
      const bool ack = founderBus::probe(address);
      if (channel < 0)
        root[address] = ack;
      if (ack && (channel < 0 || !root[address]))
        Serial.printf("  ACK 0x%02X\n", address);
    }
  }
  Serial.println(
      "Scan complete; mux isolated. ACK does not identify a device.");
}

static void handle() {
  line[length] = 0;
#ifdef GROVA_PAIRED_ACCESS
  if (strlen(line) == length && !strcmp(line, "access fingerprint")) {
    if (founderHttps::matchesCore(founderApp::deviceId()))
      Serial.printf("HTTPS certificate SHA-256 %s\n", founderHttps::fingerprint());
    else Serial.println("HTTPS board mismatch. Rebuild for this Core over USB.");
    return;
  }
  if (strlen(line) == length && !strncmp(line, "access ", 7)) {
    founderAccess::manageAccess(line + 7, Serial, WiFi.getMode() != WIFI_OFF, esp_fill_random);
    return;
  }
#endif
#ifdef GROVA_SIGNED_OTA
  // Read-only ESP-IDF queries. The application publisher pin says nothing
  // about ROM boot policy or storage encryption on this particular board.
  if (strlen(line) == length && !strcmp(line, "security")) {
    const auto mode = esp_get_flash_encryption_mode();
    const char* encryption = mode == ESP_FLASH_ENC_MODE_RELEASE ? "release" :
                             mode == ESP_FLASH_ENC_MODE_DEVELOPMENT ? "development" :
                             mode == ESP_FLASH_ENC_MODE_DISABLED ? "disabled" : "unknown";
    Serial.printf("{\"cube_id\":\"%s\",\"boot_session_id\":\"%s\",\"secure_boot\":%s,"
                  "\"flash_encryption\":\"%s\",\"encryption_enabled\":%s}\n",
                  founderApp::deviceId(), founderApp::bootSession(),
                  esp_secure_boot_enabled() ? "true" : "false", encryption,
                  esp_flash_encryption_enabled() ? "true" : "false");
    return;
  }
#endif
  if (!strcmp(line, "status")) {
    const String status = founderApp::status();
    Serial.println(status.length() ? status.c_str() : founderApp::StatusMemoryError);
  } else if (!strncmp(line, "history ", 8) && strlen(line) == length) {
    String data;
    HistoryVolume volume;
    const char* message = founderHistory::checkpoint::command(line + 8, data, volume);
    Serial.println(message ? message : data.c_str());
  } else if (!strncmp(line, "ota select ", 11)) {
    wifiOTA_cancelChannelSelection();
    if (strlen(line) == length && !strcmp(line + 11, "cancel")) {
      Serial.println("OTA channel selection cleared");
    } else if (strlen(line) == length && wifiOTA_selectChannelRelease(line + 11)) {
      Serial.printf("Next OTA selection: %s (start within 120 seconds)\n", line + 11);
    } else {
      Serial.println("Selection cleared. Require Pause, OTA ready and an exact version on the other channel");
    }
  } else if (!strcmp(line, "ota progress on") || !strcmp(line, "ota progress off")) {
    const bool enabled = !strcmp(line, "ota progress on");
    wifiOTA_setUsbProgress(enabled);
    Serial.println(enabled ? "USB OTA progress enabled for this boot" : "USB OTA progress disabled");
  } else if (!strcmp(line, "led test")) {
    Serial.println(founderLed::startTest() ? "LED test: red 3s, green 3s, blue 3s, white 1.5s, off 1.5s, then status" : "LED test requires Rest mode");
  } else if (!strcmp(line, "wifi")) {
    Serial.printf("WiFi state=%s error=%s connected=%d testing=%d storage=%d AP=%d IP=%s radio=%d reason=%u begin=%d\n",
      wifiOTA_setupState(), wifiOTA_setupError(), wifiOTA_isConnected(), wifiOTA_isTesting(),
      wifiOTA_storageReady(), wifiOTA_setupActive(), wifiOTA_getIP(), int(WiFi.status()), wifiOTA_disconnectReason(), wifiOTA_beginResult());
  } else if (!strcmp(line, "i2c")) {
    scanI2c();
  } else if (!strcmp(line, "setup")) {
    founderApp::setRest(true);
    if (wifiOTA_requestSetup()) {
      // Credentials are printed only after an explicit physical USB request.
      Serial.printf("SSID: %s\nSetup key: %s\nIP: %s\n", wifiOTA_setupSSID(),
                    wifiOTA_setupPassword(), wifiOTA_setupIP());
    } else {
      Serial.println("Setup AP could not be started; retry in 10 seconds");
    }
  } else if (!strncmp(line, "panel ", 6)) {
    if (!restMode_isEnabled()) Serial.println("Panel selection requires Rest mode");
    else if (founderDisplay::selectController(line + 6)) Serial.println("Panel profile saved");
    else Serial.println("Use panel <ssd1306|ssd1312|ssd1317|sh1107>");
  } else if (!strncmp(line, "display ", 8)) {
    unsigned rotation = 0, offset = 0;
    char extra = 0;
    if (sscanf(line, "display %u %u %c", &rotation, &offset, &extra) == 2 &&
        founderDisplay::configure(rotation, offset)) {
      Serial.println("Display configuration saved");
    } else {
      Serial.println("Use display <rotation 0..3> <panel-specific offset>");
    }
  } else if (length) {
    Serial.println(
        "Commands: status | i2c | setup | display <rotation> <offset> | ota progress on/off | ota select <version|cancel>"
        " | history save <1..8> <source> <signal> | history read <1..8>");
  }
}
void loop() {
  bool open = bool(Serial);
  if (open && !wasOpen) {
#ifdef GROVA_PAIRED_ACCESS
    Serial.println("Paired access: access fingerprint | access pause | access pair <1..8> <viewer|operator|admin>"
                   " | access mqtt <1..8> <operator|admin> <public hex> | access revoke <1..8> | access reset CONFIRM");
#endif
#ifdef GROVA_SIGNED_OTA
    Serial.println("Signed OTA qualification: security (read-only boot and flash settings)");
#endif
    Serial.println("GROVA Founder USB: status | i2c | setup | display "
                   "<rotation 0..3> <offset> | panel <controller> | ota progress on/off | ota select <version|cancel>"
                   " | history save <1..8> <source> <signal> | history read <1..8>");
  }
  wasOpen = open;
  // Bound serial work so a busy USB host cannot starve sensor/control updates.
  for (unsigned i = 0; i < 80 && Serial.available(); ++i) {
    char c = Serial.read();
    if (c == '\n' || c == '\r') {
      if (overflow) {
        if (!strncmp(line, "ota select ", 11)) wifiOTA_cancelChannelSelection();
        Serial.println("Command too long");
      } else if (length) {
        handle();
      }
      length = 0;
      overflow = false;
    } else if (length < sizeof(line) - 1) {
      line[length++] = c;
    } else {
      overflow = true;
    }
  }
}
} // namespace founderSerial
