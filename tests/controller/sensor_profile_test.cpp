#include <Arduino.h>
#include <cassert>
#include <fstream>
#include <iostream>
#include <iterator>

#include "controller/sensor_catalog.h"

unsigned long millis() { return 0; }
void delay(unsigned long) { assert(false); }

// Keep the scripted bus local to this test. Register pointers always use
// repeated starts. The sole standalone command is a BH1750 one-shot read.
static struct {
  uint16_t words[256] = {};
  uint8_t address = 0, pointer = 0;
  unsigned writes = 0, requests = 0, remaining = 0;
  bool queued = false, nack = false, shortRead = false, receiveError = false;
  void beginTransmission(uint8_t target) { assert(address == target && !queued); }
  size_t write(uint8_t byte) {
    assert(!queued);
    queued = true;
    ++writes;
    pointer = byte;
    return 1;
  }
  int endTransmission(bool stop) {
    assert(queued && (stop == (address == 0x23)));
    if (stop) assert(pointer == 0x20);
    queued = false;
    return nack ? 2 : 0;
  }
  uint8_t requestFrom(uint8_t target, uint8_t length) {
    assert(address == target && !queued && (length == 1 || length == 2));
    ++requests;
    remaining = length;
    return shortRead ? length - 1 : length;
  }
  int read() {
    assert(remaining);
    return receiveError ? -1 : (words[pointer] >> (8 * --remaining)) & 0xff;
  }
} profileBus;

#define Wire profileBus
#include "controller/sensor_profile_json.h"
#undef Wire

using namespace founderProfiles;
using Progress = Sensor::Progress;

static Profile profile(const char* text) {
  JsonDocument input;
  Profile p;
  assert(founderJson::readStrictObject(text, strlen(text), input));
  assert(parse(input.as<JsonObjectConst>(), p));
  JsonDocument output;
  describe(output.to<JsonObject>(), p);
  Profile roundTrip;
  assert(parse(output.as<JsonObjectConst>(), roundTrip) && same(p, roundTrip));
  return p;
}

static Profile shipped(const char* model) {
  std::ifstream file(std::string("profiles/sensors/") + model + ".grovasensor");
  assert(file);
  const std::string text{std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
  auto p = profile(text.c_str());
  assert(!strcmp(p.model, model));
  return p;
}

int main() {
  auto light = shipped("BH1750");
  auto tmp = shipped("TMP102");
  auto mcp = shipped("MCP9808");
  auto lm75 = shipped("LM75B");
  auto custom = profile(R"({"version":1,"model":"Room1","protocol":"register","address":49,"signal":"climate.temperature_c",
    "register":7,"bytes":2,"endian":"le","signed":true,"shift":4,"scale":0.0625,"offset":2})");

  // Unknown keys, coercions, bad layouts and collisions cannot replace a valid proposal.
  const auto reject = [&](const Profile& base, const char* key, auto value) {
    JsonDocument doc;
    describe(doc.to<JsonObject>(), base);
    doc[key] = value;
    auto kept = mcp;
    assert(!parse(doc.as<JsonObjectConst>(), kept) && same(kept, mcp));
  };
  reject(light, "version", 2);
  reject(light, "register", 1);
  reject(light, "address", 49);
  reject(tmp, "model", "tmp102");
  reject(mcp, "signal", "light.lux");
  reject(custom, "command", 255);
  reject(custom, "protocol", "script");
  reject(custom, "signal", "other");
  reject(custom, "register", 256);
  reject(custom, "bytes", 3);
  reject(custom, "signed", 1);
  reject(custom, "shift", 16);
  reject(custom, "endian", "middle");
  reject(custom, "scale", 0);
  reject(custom, "scale", 1000000.01);
  reject(custom, "scale", NAN);
  reject(custom, "offset", -INFINITY);
  reject(custom, "offset", "0");
  reject(custom, "address", 0x31 + 0.5);
  for (int addr : {7, 0x78, 0x3C, 0x3D, 0x51, 0x70, 0x29, 0x44, 0x76}) reject(custom, "address", addr);
  for (auto name : {"", "2test", "A+b", "abcdefghijklmnopqrstuvwxyz123", "sht41", "bmp280",
                    "Veml7700", "BH1750", "TMP102", "Mcp9808"}) reject(custom, "model", name);
  reject(custom, "model", JsonString("A\0B", 3));
  auto invalid = custom;
  invalid.isSigned = 2;
  assert(!valid(invalid));
  memset(invalid.model, 'A', sizeof(invalid.model));
  invalid.isSigned = 1;
  assert(!valid(invalid));

  Sensor sensor;
  float sample = -1;
  uint32_t stamp = 42;
  auto step = [&](uint32_t time) { return sensor.step(time, sample, stamp); };
  auto start = [&](const Profile& p) {
    sensor.configure(p);
    assert(!sensor.pending());
    profileBus = {};
    profileBus.address = p.address;
  };
  auto first = [&](float expected) {
    assert(step(1000) == Progress::Ready && sensor.pending());
    const auto count = profileBus.requests;
    assert(step(1002) == Progress::Sample && !sensor.pending());
    assert(stamp == 1000 && sample == expected && profileBus.requests == count);
  };
  start(invalid);
  assert(step(0) == Progress::Failed && !profileBus.writes);
  start(light);
  const auto at = UINT32_MAX - 50;
  profileBus.words[0x20] = 768;
  assert(step(at) == Progress::Waiting && sensor.pending());
  assert(step(at + 179) == Progress::Waiting && !profileBus.requests);
  assert(step(at + 180) == Progress::Ready && sample == -1 && stamp == 42);
  assert(step(at + 181) == Progress::Sample && sample == 640 && stamp == at);
  assert(profileBus.writes == 1 && profileBus.requests == 1);
  profileBus.words[0x20] = 0xFFFF;
  assert(step(2000) == Progress::Waiting && step(2180) == Progress::Invalid);
  assert(sample == 640 && stamp == at && !sensor.pending());
  assert(step(4000) == Progress::Waiting);
  sensor.reset();
  assert(!sensor.pending() && step(4180) == Progress::Waiting && profileBus.requests == 2);
  profileBus.shortRead = true;
  assert(step(4360) == Progress::Failed && !sensor.pending());

  start(tmp);
  profileBus.words[1] = 0x60A0;
  profileBus.words[0] = 0x1780;
  first(23.5f);
  profileBus.words[0] = 0xFFC0;
  assert(step(3000) == Progress::Sample && sample == -0.25f);
  profileBus.words[1] |= 0x10;
  profileBus.words[0] = 0x4101;
  assert(step(5000) == Progress::Sample && sample == 130);
  profileBus.words[1] |= 0x0100;
  assert(step(7000) == Progress::Failed && stamp == 5000);
  profileBus.words[1] = 0;
  assert(step(9000) == Progress::Failed);

  start(mcp);
  auto& reg = profileBus.words;
  reg[5] = 0xFF60;  // -10 C with all three alert flags set.
  assert(step(1) == Progress::Failed);
  reg[6] = 0x54;
  assert(step(2) == Progress::Failed);
  reg[7] = 0x0401;
  first(-10);
  reg[5] = 0x0190;
  assert(step(3000) == Progress::Sample && sample == 25);
  reg[6] = 0x53;
  assert(step(5000) == Progress::Failed && stamp == 3000);

  start(lm75);
  profileBus.words[0] = 0x1780;
  first(23.5f);
  profileBus.words[0] = 0xFF80;
  assert(step(3000) == Progress::Sample && sample == -0.5f);

  start(custom);
  profileBus.words[7] = 0x80FE;  // LE 0xFE80, signed 12-bit -24, times 0.0625 plus two.
  first(0.5f);
  profileBus.words[7] = 0x0080;
  assert(step(3000) == Progress::Invalid && stamp == 1000);
  profileBus.nack = true;
  const auto reads = profileBus.requests;
  assert(step(5000) == Progress::Failed && profileBus.requests == reads);
  custom.bytes = 1;
  custom.shift = 0;
  custom.scale = -0.5f;
  start(custom);
  profileBus.words[7] = 0xFC;
  first(4);
  profileBus.receiveError = true;
  assert(step(3000) == Progress::Failed && stamp == 1000);
  custom.isSigned = 0;
  custom.bytes = 2;
  custom.littleEndian = 0;
  custom.scale = 1;
  custom.signal = SIGNAL_LIGHT_LUX;
  start(custom);
  profileBus.words[7] = 0xABCD;
  first(0xABCD + 2);
  std::cout << "Runtime sensor profiles: schema, chip checks, register decoding, timing and I2C faults passed\n";
}
