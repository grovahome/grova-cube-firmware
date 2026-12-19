#pragma once

#include <cerrno>
#include <cstdio>
#include <cstring>
#include <utility>
#include "controller/app.h"
#include "controller/history.h"
#include "controller/storage_checksum.h"

namespace founderHistory {
namespace checkpoint {
// Eight create-only slots on a separately prepared filesystem. The payload
// is the existing single-series live export, never replayed into the recorder.
constexpr size_t MaxBytes = 12 * 1024;
struct Header {
  char magic[4];
  uint32_t bytes;
  uint32_t checksum;
};
static_assert(sizeof(Header) == 12, "History checkpoint header");

// OTA leaves the installed partition table unchanged. Validate the
// complete set of ranges again before mounting an existing filesystem.
struct PartitionCheck {
  static constexpr uint32_t Offset = 0xc90000, Size = 0x360000;
  bool found = false, valid = true;

  void inspect(const char* label, uint8_t type, uint8_t subtype, uint32_t start, uint32_t bytes, bool encrypted) {
    if (!strcmp(label, "spiffs")) {
      valid = valid && !found && type == 1 && subtype == 0x82 && start == Offset && bytes == Size && !encrypted;
      found = true;
    } else if (start < Offset + Size && uint64_t(start) + bytes > Offset) {
      valid = false;
    }
  }
  bool ready() const { return valid && found; }
};

inline bool hasWriteReserve(size_t total, size_t used) {
  return used <= total / 2 && total - used >= 64 * 1024;
}

inline bool readFile(const char* path, String& output, const String* expected = nullptr) {
  FILE* file = fopen(path, "rb");
  if (!file) return false;
  Header header{};
  bool ok = fread(&header, sizeof(header), 1, file) == 1 && !memcmp(header.magic, "GH01", 4) &&
            header.bytes && header.bytes <= MaxBytes &&
            (expected ? expected->length() == header.bytes : output.reserve(header.bytes));
  char block[256];
  uint32_t checksum = founderStorage::bytesChecksum(nullptr, 0);
  for (size_t n = 0; ok && n < header.bytes;) {
    const size_t length = header.bytes - n < sizeof(block) ? header.bytes - n : sizeof(block);
    ok = fread(block, 1, length, file) == length;
    for (size_t i = 0; ok && i < length; ++i) ok = uint8_t(block[i]) >= 32;
    if (!ok) break;
    checksum = founderStorage::bytesChecksum(block, length, checksum);
    ok = expected ? !memcmp(block, expected->c_str() + n, length) : output.concat(block, length);
    n += length;
  }
  ok = ok && checksum == header.checksum && fgetc(file) == EOF && feof(file) && !ferror(file);
  return fclose(file) == 0 && ok;
}

inline bool createFile(const char* path, const String& body) {
  if (!body.length() || body.length() > MaxBytes) return false;
  // A failed attempt can consume its slot. Never truncate or remove a
  // previous file, including an incomplete one from an interrupted save.
  if (FILE* existing = fopen(path, "rb")) {
    fclose(existing);
    return false;
  }
  if (errno != ENOENT) return false;
  FILE* file = fopen(path, "wbx");
  if (!file) return false;
  const Header header{{'G','H','0','1'}, uint32_t(body.length()),
                      founderStorage::bytesChecksum(body.c_str(), body.length())};
  const bool written = fwrite(&header, sizeof(header), 1, file) == 1 &&
                       fwrite(body.c_str(), 1, body.length(), file) == body.length() &&
                       fflush(file) == 0 && !ferror(file);
  String unused;
  return fclose(file) == 0 && written && readFile(path, unused, &body);
}

inline bool localCapture(const String& body) {
  // Only emit single-line exports produced for this Core. Treat the
  // snapshot as data. It never reaches command or sensor dispatch.
  char prefix[96];
  const int n = snprintf(prefix, sizeof(prefix), "{\"capture\":{\"cube_id\":\"%s\",\"boot_session_id\":\"",
                         founderApp::deviceId());
  if (!*founderApp::deviceId() || n <= 0 || size_t(n) >= sizeof(prefix) || body.length() <= size_t(n + 16) ||
      memcmp(body.c_str(), prefix, n)) return false;
  const char* boot = body.c_str() + n;
  return strspn(boot, "0123456789abcdef") == 16 && boot[16] == '"';
}

template<class Volume>
const char* command(const char* input, String& response, Volume& volume) {
  response = "";
  if (!founderApp::stationChangeAllowed()) return "History requires saved Pause and idle outputs";
  const bool save = !strncmp(input, "save ", 5);
  if ((!save && strncmp(input, "read ", 5)) || input[5] < '1' || input[5] > '8' ||
      (save ? input[6] != ' ' : input[6] != 0)) return "Use history save N SOURCE SIGNAL or history read N (1..8)";
  String body;
  if (save) {
    const char* start = input + 7;
    const char* end = strchr(start, ' ');
    if (!end || end == start || end - start >= 40 || !end[1] || strchr(end + 1, ' ') || strlen(end + 1) > 64)
      return "Invalid history source or signal";
    char source[40]{};
    memcpy(source, start, end - start);
    const String id(source), signal(end + 1);
    if (id.length() != size_t(end - start) || signal.length() != strlen(end + 1) ||
        sensorSeriesJson(id, signal, founderApp::deviceId(), founderApp::bootSession(), body) != 200 ||
        body.length() > MaxBytes || !localCapture(body)) return "History series unavailable";
  }
  const char* path = volume.open(input[5], save);
  if (!path) return "History storage unavailable";
  if (save) {
    return createFile(path, body) ? "History saved and verified" : "History slot occupied or write unverified";
  }
  if (!readFile(path, body) || !localCapture(body)) return "History slot missing or invalid";
  response = std::move(body);
  return nullptr;
}
}  // namespace checkpoint
}  // namespace founderHistory
