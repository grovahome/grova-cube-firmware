#include "controller/dashboard_layout.h"

#include <Preferences.h>
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <memory>
#include <new>
#include <utility>

#include "controller/json_response.h"
#include "controller/nvs_capacity.h"
#include "controller/strict_json.h"
#include "controller/storage_checksum.h"
#include "controller/storage_readback.h"

namespace founderDashboard {
namespace {
constexpr char StorageKey[] = "dashboard";
// Prefix, rather than append, so a short record cannot lose just its checksum.
using Header = char[sizeof("GDL2:00000000:")];
constexpr size_t HeaderBytes = sizeof(Header) - 1;

bool makeHeader(Header& header, uint32_t checksum) {
  return snprintf(header, sizeof(header), "GDL2:%08lx:", static_cast<unsigned long>(checksum)) ==
         static_cast<int>(HeaderBytes);
}

constexpr char Empty[] = R"({"version":1,"revision":0,"layout":null})";
constexpr Error Invalid{"DASHBOARD_LAYOUT_INVALID", "Invalid dashboard layout"};
constexpr Error Unreadable{"DASHBOARD_LAYOUT_UNAVAILABLE", "Dashboard layout unavailable"};
constexpr Error Stale{"DASHBOARD_LAYOUT_REVISION", "Dashboard layout changed; load the current revision"};
constexpr Error RevisionLimit{"DASHBOARD_LAYOUT_REVISION_LIMIT", "Dashboard layout revision limit reached"};
constexpr Error Serialization{"DASHBOARD_LAYOUT_SERIALIZE", "Dashboard layout exceeds storage limits"};
constexpr Error StorageWrite{"DASHBOARD_LAYOUT_WRITE", "Dashboard layout could not be saved"};
constexpr Error StorageSpace{"RESTORE_SPACE", "Insufficient or unknown NVS space for dashboard layout"};

bool validIdentifier(JsonVariantConst value, size_t maximum) {
  const auto text = value.as<JsonString>();
  if (!text || !text.size() || text.size() > maximum) return false;
  for (size_t i = 0; i < text.size(); ++i) {
    const char ch = text.c_str()[i];
    if ((ch >= 'A' && ch <= 'Z') || (ch >= 'a' && ch <= 'z') ||
        (ch >= '0' && ch <= '9')) continue;
    if (ch != '.' && ch != '_' && ch != '-' && ch != '@' && ch != '/' && ch != '|') return false;
  }
  return true;
}

bool validIdentifiers(JsonVariantConst value, unsigned limit, size_t width) {
  if (!value.is<JsonArrayConst>() || value.size() > limit) return false;
  for (const auto item : value.as<JsonArrayConst>()) {
    if (!validIdentifier(item, width)) return false;
  }
  return true;
}

bool validLayout(JsonVariantConst value) {
  const auto layout = value.as<JsonObjectConst>();
  if (layout.size() != 5 || !validIdentifiers(layout["hidden"], 64, 100) ||
      !validIdentifiers(layout["order"], 512, 100) || !validIdentifiers(layout["wide"], 512, 100) ||
      !validIdentifiers(layout["sourceCards"], 512, 100)) return false;
  const auto sources = layout["sources"].as<JsonArrayConst>();
  if (sources.isNull() || sources.size() > 64) return false;
  for (const auto pair : sources) {
    if (!pair.is<JsonArrayConst>() || pair.size() != 2 ||
        !validIdentifier(pair[0], 80) || !validIdentifier(pair[1], 80)) return false;
  }
  return true;
}

bool read(Preferences& preferences, String& raw, uint32_t& revision) {
  revision = 0;
  const auto presence = founderStorage::probeKey(preferences, StorageKey);
  if (presence == founderStorage::KeyState::Inconsistent) return false;
  if (presence == founderStorage::KeyState::Missing) {
    raw = Empty;
    return raw == Empty;
  }
  const size_t length = preferences.getBytesLength(StorageKey);
  if (!length || length > MaxLayoutBytes + HeaderBytes) return false;
  std::unique_ptr<char[]> bytes(new (std::nothrow) char[length + 1]);
  if (!bytes || preferences.getBytes(StorageKey, bytes.get(), length) != length) return false;
  bytes[length] = 0;
  const char* json = bytes.get();
  size_t jsonLength = length;
  if (json[0] != '{') {
    if (length <= HeaderBytes) return false;
    json += HeaderBytes;
    jsonLength -= HeaderBytes;
    Header expected;
    if (!makeHeader(expected, founderStorage::bytesChecksum(json, jsonLength)) ||
        memcmp(bytes.get(), expected, HeaderBytes) != 0) return false;
  }
  raw = "";
  if (jsonLength > MaxLayoutBytes || !raw.concat(json, jsonLength)) return false;
  bytes.reset();
  JsonDocument record;
  if (!founderJson::readStrictObject(raw, record) || record.size() != 3) return false;
  const auto saved = record.as<JsonObjectConst>();
  if (!saved["version"].is<unsigned>() || saved["version"].as<unsigned>() != 1 ||
      !saved["revision"].is<uint32_t>() || !validLayout(saved["layout"])) return false;
  revision = saved["revision"].as<uint32_t>();
  return revision != 0;
}
}

int snapshot(Preferences& preferences, bool storageReady, String& output) {
  uint32_t revision;
  String raw;
  if (!storageReady || !read(preferences, raw, revision)) return 503;
  output = std::move(raw);
  return 200;
}

static const Error* persist(Preferences& preferences, bool storageReady, JsonVariantConst layout,
                            JsonVariantConst expectedRevision, bool reset, bool validateOnly, size_t* recordBytes = nullptr) {
  if (!expectedRevision.is<uint32_t>() || (!reset && !validLayout(layout))) return &Invalid;
  uint32_t revision;
  String record;
  if (!storageReady || !read(preferences, record, revision)) return &Unreadable;
  if (revision != expectedRevision.as<uint32_t>()) return &Stale;
  if (revision == UINT32_MAX) return &RevisionLimit;
  JsonDocument next;
  next["version"] = 1;
  next["revision"] = revision + 1;
  if (reset) {
    auto defaults = next["layout"].to<JsonObject>();
    for (const auto* key : {"hidden", "order", "wide", "sources", "sourceCards"}) {
      defaults[key].to<JsonArray>();
    }
  } else {
    next["layout"].set(layout);
  }
  if (next.overflowed()) return &Serialization;
  founderStorage::ChecksumWriter checksum;
  const size_t length = serializeJson(next, checksum);
  Header header;
  record = "";
  if (length > MaxLayoutBytes || !makeHeader(header, checksum.value) ||
      !record.reserve(HeaderBytes + length) || !record.concat(header, HeaderBytes) ||
      !founderJson::appendObject(record, next) || record.length() != HeaderBytes + length) {
    return &Serialization;
  }
  if (validateOnly) {
    if (recordBytes) *recordBytes = record.length();
    return nullptr;
  }
  if (!reset && !founderStorage::hasMinimumSpace(record.length())) return &StorageSpace;
  if (founderStorage::writeVerified(preferences, StorageKey, record.c_str(), record.length()) !=
      founderStorage::StorageWrite::Confirmed) {
    return &StorageWrite;
  }
  return nullptr;
}

const Error* save(Preferences& preferences, bool storageReady, JsonVariantConst layout,
                  JsonVariantConst expectedRevision, bool validateOnly, size_t* recordBytes) {
  return persist(preferences, storageReady, layout, expectedRevision, false, validateOnly, recordBytes);
}

const Error* reset(Preferences& preferences, bool storageReady, JsonVariantConst expectedRevision) {
  return persist(preferences, storageReady, {}, expectedRevision, true, false);
}
}
