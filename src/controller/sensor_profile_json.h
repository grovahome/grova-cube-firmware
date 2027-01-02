#pragma once

#include "controller/sensor_profile.h"
#include "controller/strict_json.h"

namespace founderProfiles {
// Call after founderJson::readStrictObject, which also rejects duplicate keys.
inline bool parse(JsonObjectConst item, Profile& result) {
  const auto model = item["model"].as<JsonString>();
  const auto signal = item["signal"].as<JsonString>();
  const auto protocol = item["protocol"].as<JsonString>();
  Profile p;
  if (!item["version"].is<unsigned>() || item["version"].as<unsigned>() != 1 ||
      !model.size() || model.size() >= sizeof(p.model) || strlen(model.c_str()) != model.size() ||
      !item["address"].is<uint8_t>() || !signal.size() || strlen(signal.c_str()) != signal.size() ||
      !signalRegistry_idFromName(signal.c_str(), p.signal) ||
      !protocol.size() || strlen(protocol.c_str()) != protocol.size()) return false;
  memcpy(p.model, model.c_str(), model.size());
  p.address = item["address"];
  if (protocol == "bh1750") p.protocol = Protocol::BH1750;
  else if (protocol == "tmp102") p.protocol = Protocol::TMP102;
  else if (protocol == "mcp9808") p.protocol = Protocol::MCP9808;
  else if (protocol == "register") {
    const auto endian = item["endian"].as<JsonString>();
    if (!item["register"].is<uint8_t>() || !item["bytes"].is<uint8_t>() ||
        !item["signed"].is<bool>() || !item["shift"].is<uint8_t>() ||
        endian.size() != 2 || !(endian == "le" || endian == "be") ||
        !item["scale"].is<double>() || !item["offset"].is<double>() ||
        fabs(item["scale"].as<double>()) > 1000000 || fabs(item["offset"].as<double>()) > 1000000) return false;
    p.reg = item["register"];
    p.bytes = item["bytes"];
    p.isSigned = item["signed"].as<bool>();
    p.littleEndian = endian == "le";
    p.shift = item["shift"];
    p.scale = item["scale"];
    p.offset = item["offset"];
  } else return false;
  // Every required key has been checked above, so a larger object has extras.
  if (item.size() != (p.protocol == Protocol::Register ? 12 : 5) || !valid(p)) return false;
  result = p;
  return true;
}

inline void describe(JsonObject item, const Profile& p) {
  item["version"] = 1;
  item["model"] = JsonString(p.model);  // Copy the used bytes, not a linked 29-byte array.
  item["address"] = p.address;
  item["signal"] = signalRegistry_name(p.signal);
  switch (p.protocol) {
    case Protocol::BH1750: item["protocol"] = "bh1750"; break;
    case Protocol::TMP102: item["protocol"] = "tmp102"; break;
    case Protocol::MCP9808: item["protocol"] = "mcp9808"; break;
    case Protocol::Register:
      item["protocol"] = "register";
      item["register"] = p.reg;
      item["bytes"] = p.bytes;
      item["signed"] = bool(p.isSigned);
      item["endian"] = p.littleEndian ? "le" : "be";
      item["shift"] = p.shift;
      item["scale"] = p.scale;
      item["offset"] = p.offset;
      break;
  }
}
}  // namespace founderProfiles
