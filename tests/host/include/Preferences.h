#pragma once
#include "Arduino.h"
#include <map>
#include <vector>
#include <functional>
namespace testNvs {
inline std::map<std::string, std::vector<uint8_t>> data;
inline bool failWrites = false;
inline unsigned writeAttempts = 0;
inline std::function<void(const std::string&)> afterWrite;
inline std::string failBegin;
inline std::string failKey;
inline std::string secondFailKey;
// Model a failed commit acknowledgement with bytes already visible on reboot.
inline std::string failCommitKey;
inline std::string failReadKey;
inline std::string failLengthKey;
inline std::string missKeyOnce;
}
class Preferences {
  std::string name;
  std::string key(const char* k) const { return name + "/" + k; }
  template<class T> T read(const char* k, T fallback) {
    auto it = testNvs::data.find(key(k));
    if (testNvs::failReadKey == key(k) || it == testNvs::data.end() || it->second.size() != sizeof(T)) return fallback;
    T result; memcpy(&result, it->second.data(), sizeof(T)); return result;
  }
public:
  bool begin(const char* n, bool = false) { name = n; return name != testNvs::failBegin; }
  bool isKey(const char* k) {
    if (testNvs::missKeyOnce == key(k)) {
      testNvs::missKeyOnce.clear();
      return false;
    }
    return testNvs::data.count(key(k)) != 0;
  }
  size_t getBytesLength(const char* k) {
    return testNvs::failLengthKey != key(k) && isKey(k) ? testNvs::data[key(k)].size() : 0;
  }
  size_t getBytes(const char* k, void* output, size_t size) {
    const size_t length = getBytesLength(k);
    if (testNvs::failReadKey == key(k) || !length || length > size) return 0;
    const auto& bytes = testNvs::data[key(k)];
    memcpy(output, bytes.data(), bytes.size()); return bytes.size();
  }
  size_t putBytes(const char* k, const void* input, size_t size) {
    ++testNvs::writeAttempts;
    if (testNvs::failWrites || testNvs::failKey == key(k) || testNvs::secondFailKey == key(k)) return 0;
    const auto* bytes = static_cast<const uint8_t*>(input);
    testNvs::data[key(k)] = std::vector<uint8_t>(bytes, bytes + size); if(testNvs::afterWrite)testNvs::afterWrite(key(k));
    return testNvs::failCommitKey == key(k) ? 0 : size;
  }
  size_t putBool(const char* k, bool value) { return putBytes(k, &value, sizeof(value)); }
  bool getBool(const char* k, bool value = false) { return getUChar(k, value ? 1 : 0) == 1; }
  uint8_t getUChar(const char* k, uint8_t value = 0) { return read(k, value); }
  int8_t getChar(const char* k, int8_t value = 0) { return read(k, value); }
  int32_t getInt(const char* k, int32_t value = 0) { return read(k, value); }
  uint32_t getULong(const char* k, uint32_t value = 0) { return read(k, value); }
  uint32_t getUInt(const char* k, uint32_t value = 0) { return read(k, value); }
  String getString(const char* k, String value = String()) {
    return isKey(k) ? String(reinterpret_cast<const char*>(testNvs::data[key(k)].data())) : value;
  }
};
