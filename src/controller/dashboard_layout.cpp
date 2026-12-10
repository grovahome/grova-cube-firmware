#include "controller/dashboard_layout.h"

#include <Preferences.h>
#include <initializer_list>
#include <memory>
#include <new>
#include <utility>

#include "controller/json_response.h"
#include "controller/strict_json.h"

namespace founderDashboard {
namespace {
constexpr char StorageKey[] = "dashboard";
constexpr char Empty[] = R"({"version":1,"revision":0,"layout":null})";
constexpr Error Invalid{"DASHBOARD_LAYOUT_INVALID", "Invalid dashboard layout"};
constexpr Error Unreadable{"DASHBOARD_LAYOUT_UNAVAILABLE", "Dashboard layout unavailable"};
constexpr Error Stale{"DASHBOARD_LAYOUT_REVISION", "Dashboard layout changed; load the current revision"};
constexpr Error RevisionLimit{"DASHBOARD_LAYOUT_REVISION_LIMIT", "Dashboard layout revision limit reached"};
constexpr Error Serialization{"DASHBOARD_LAYOUT_SERIALIZE", "Dashboard layout exceeds storage limits"};
constexpr Error StorageWrite{"DASHBOARD_LAYOUT_WRITE", "Dashboard layout could not be saved"};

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
  if (!preferences.isKey(StorageKey)) {
    raw = Empty;
    return raw == Empty;
  }
  const size_t length = preferences.getBytesLength(StorageKey);
  if (!length || length > MaxLayoutBytes) return false;
  std::unique_ptr<char[]> bytes(new (std::nothrow) char[length + 1]);
  if (!bytes || preferences.getBytes(StorageKey, bytes.get(), length) != length) return false;
  raw = "";
  if (!raw.concat(bytes.get(), length)) return false;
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
                            JsonVariantConst expectedRevision, bool reset, bool validateOnly) {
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
  if (!founderJson::writeBoundedObject(record, next, MaxLayoutBytes)) return &Serialization;
  if (validateOnly) return nullptr;
  if (preferences.putBytes(StorageKey, record.c_str(), record.length()) != record.length()) {
    return &StorageWrite;
  }
  return nullptr;
}

const Error* save(Preferences& preferences, bool storageReady, JsonVariantConst layout,
                  JsonVariantConst expectedRevision, bool validateOnly) {
  return persist(preferences, storageReady, layout, expectedRevision, false, validateOnly);
}

const Error* reset(Preferences& preferences, bool storageReady, JsonVariantConst expectedRevision) {
  return persist(preferences, storageReady, {}, expectedRevision, true, false);
}
}
