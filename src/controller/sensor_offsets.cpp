#include "controller/sensor_offsets.h"

#include "controller/storage_checksum.h"
#include "controller/storage_readback.h"

namespace founderOffsets {
static constexpr char Key[] = "sensor-offsets";
static uint32_t digest(const Table& table) {
  return founderStorage::bytesChecksum(&table, offsetof(Table, checksum));
}
static bool validEntry(const Entry& entry) {
  if (entry.channel == Channel::Empty) {
    const Entry empty{};
    return !memcmp(&entry, &empty, sizeof(empty));
  }
  if (entry.reserved[0] || entry.reserved[1] ||
      !memchr(entry.source, 0, sizeof(entry.source)) || !memchr(entry.serial, 0, sizeof(entry.serial))) return false;
  const unsigned width = !strncmp(entry.source, "SHT4x@", 6) ? 8 :
                         !strncmp(entry.source, "SCD41@", 6) ? 12 : 0;
  if (!width || strlen(entry.serial) != width || strspn(entry.serial, "0123456789ABCDEF") != width) return false;
  const bool temperature = entry.channel == Channel::Temperature;
  if (!temperature && entry.channel != Channel::Humidity) return false;
  const int span = temperature ? 125000 : 100000;
  return entry.milli && entry.milli >= -span && entry.milli <= span &&
         founderDevices::supportsReference({entry.source, temperature ? SIGNAL_CLIMATE_TEMPERATURE_C :
                                                                        SIGNAL_CLIMATE_HUMIDITY_PCT});
}
static bool validTable(const Table& table) {
  if (table.version != 1 || !table.revision || table.checksum != digest(table)) return false;
  for (const auto& entry : table.entries) {
    if (!validEntry(entry)) return false;
    if (entry.channel == Channel::Empty) continue;
    for (const auto& other : table.entries) {
      if (&entry == &other) break;
      if (entry.channel == other.channel && !strcmp(entry.source, other.source)) return false;
    }
  }
  return true;
}

void begin(Preferences& storage, bool available) {
  auto& data = registry();
  data.table = Table{};
  using founderStorage::KeyState;
  const auto state = available ? founderStorage::probeKey(storage, Key) : KeyState::Inconsistent;
  data.ready = state == KeyState::Missing;
  if (state != KeyState::Present) return;
  Table saved;
  if (storage.getBytesLength(Key) == sizeof(saved) &&
      storage.getBytes(Key, &saved, sizeof(saved)) == sizeof(saved) && validTable(saved)) {
    data.table = saved;
    data.ready = true;
  }
}

static const char* text(JsonVariantConst field) {
  const auto value = field.as<JsonString>();
  return value && strlen(value.c_str()) == value.size() ? value.c_str() : nullptr;
}

static bool update(Table& next, JsonObjectConst request) {
  const auto* source = text(request["source"]);
  const auto* serial = text(request["serial_hex"]);
  const auto* name = text(request["signal"]);
  if (!source || !serial || !name || !request["offset_milli"].is<int32_t>() ||
      strlen(source) >= sizeof(Entry::source) || strlen(serial) >= sizeof(Entry::serial)) return false;
  const auto signal = !strcmp(name, signalRegistry_name(SIGNAL_CLIMATE_TEMPERATURE_C)) ? SIGNAL_CLIMATE_TEMPERATURE_C :
                      !strcmp(name, signalRegistry_name(SIGNAL_CLIMATE_HUMIDITY_PCT)) ? SIGNAL_CLIMATE_HUMIDITY_PCT :
                      SIGNAL_COUNT;
  if (signal == SIGNAL_COUNT) return false;
  Entry entry{};
  entry.channel = channelFor(signal);
  entry.milli = request["offset_milli"].as<int32_t>();
  strcpy(entry.source, source);
  strcpy(entry.serial, serial);
  Entry* target = nullptr;
  for (auto& row : next.entries) {
    if (row.channel == entry.channel && !strcmp(row.source, source)) {
      // Never replace a different serial implicitly. Remove the old
      // binding by its exact key, even if that sensor is now absent.
      if (strcmp(row.serial, serial)) return false;
      if (!entry.milli) {
        row = {};
        return true;
      }
      target = &row;
      break;
    }
    if (!target && row.channel == Channel::Empty) target = &row;
  }
  if (!target || !entry.milli || !validEntry(entry) || !founderDevices::matchesSerial(source, serial)) return false;
  const auto sample = founderDevices::readInstance({source, signal});
  if (sample.quality != grovaSignal::Quality::Valid || !inRange(entry.channel, sample.value) ||
      !inRange(entry.channel, sample.value + entry.milli / 1000.0f)) return false;
  *target = entry;
  return true;
}

Result change(Preferences& storage, JsonObjectConst request, bool reset) {
  auto& data = registry();
  if (!request["expected_revision"].is<uint32_t>() ||
      request["expected_revision"].as<uint32_t>() != data.table.revision ||
      !request["confirm"].is<bool>() || !request["confirm"].as<bool>() ||
      request["boot_session_id"].isUnbound() || data.table.revision == UINT32_MAX ||
      request.size() != (reset ? 4u : 8u) + !request["cmd_id"].isUnbound() + !request["expires_at_s"].isUnbound())
    return Result::Invalid;
  Table next = data.table;
  if (reset) {
    if (data.ready) return Result::Invalid;
    for (auto& row : next.entries) row = {};
  } else {
    if (!data.ready || !update(next, request)) return Result::Invalid;
    if (!memcmp(next.entries, data.table.entries, sizeof(next.entries))) return Result::Saved;
  }
  ++next.revision;
  next.checksum = digest(next);
  const auto result = founderStorage::writeVerified(storage, Key, &next, sizeof(next));
  if (result != founderStorage::StorageWrite::Confirmed) {
    if (result == founderStorage::StorageWrite::Unverified) data.ready = false;
    return Result::Storage;
  }
  data.table = next;
  data.ready = true;
  return Result::Saved;
}
}  // namespace founderOffsets
