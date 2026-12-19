#pragma once
#include <algorithm>
#include <cstdint>
#include <cstring>
#include <cstdlib>
#include <sstream>
#include <string>
#include <type_traits>
#include <cstdio>
using std::min;
using std::max;
unsigned long millis();
void delay(unsigned long);
#define PROGMEM
namespace testString {
inline constexpr size_t NoLimit = static_cast<size_t>(-1);
inline size_t reserveLimit = NoLimit, appendLimit = NoLimit, largestReserve = 0;
inline void (*afterConcat)() = nullptr;
inline bool (*rejectConcat)(const char*, size_t) = nullptr;
}
class String {
  std::string value;
  unsigned growths = 0;

  void append(const char* text, size_t size) {
    const auto previousCapacity = value.capacity();
    value.append(text, size);
    growths += value.capacity() > previousCapacity;
  }
public:
  String(const char* text = "") : value(text ? text : "") {}
  String(float number, int decimals) {
    std::ostringstream stream;
    stream.setf(std::ios::fixed); stream.precision(decimals); stream << number;
    value = stream.str();
  }
  bool reserve(size_t size) {
    testString::largestReserve = std::max(testString::largestReserve, size);
    if (size > testString::reserveLimit) return false;
    const auto previousCapacity = value.capacity();
    value.reserve(size);
    growths += value.capacity() > previousCapacity;
    return true;
  }
  bool concat(const char* text) { return concat(text, strlen(text)); }
  bool concat(const String& text) { return concat(text.c_str(), text.length()); }
  bool concat(char text) { return concat(&text, 1); }
  template<class T, std::enable_if_t<std::is_integral_v<T>, int> = 0>
  bool concat(T number) { return concat(std::to_string(number).c_str()); }
  bool concat(const char* text, size_t length) {
    if (value.size() + length > testString::appendLimit ||
        (testString::rejectConcat && testString::rejectConcat(text, length))) return false;
    append(text, length);
    if (testString::afterConcat) testString::afterConcat();
    return true;
  }
  void remove(size_t index) { value.erase(index); }
  const char* c_str() const { return value.c_str(); }
  bool operator==(const char* text) const { return value == text; }
  bool operator!=(const char* text) const { return value != text; }
  size_t length() const { return value.length(); }
  unsigned capacityGrowths() const { return growths; }
  int indexOf(const char* text) const {
    const auto found = value.find(text);
    return found == std::string::npos ? -1 : static_cast<int>(found);
  }
  int indexOf(const String& needle) const { return indexOf(needle.c_str()); }
  int indexOf(char needle, size_t start = 0) const {
    const auto found = value.find(needle, start);
    return found == std::string::npos ? -1 : static_cast<int>(found);
  }
  String substring(size_t start, size_t end) const { return value.substr(start, end-start).c_str(); }
  float toFloat() const { return std::strtof(c_str(), nullptr); }
  void toCharArray(char* output, size_t size) const {
    if (size) std::snprintf(output, size, "%s", c_str());
  }
  bool startsWith(const char* prefix, size_t start) const { return value.compare(start, strlen(prefix), prefix) == 0; }
  char operator[](size_t i) const { return value[i]; }
  String& operator+=(const char* text) { append(text, strlen(text)); return *this; }
  String& operator+=(char text) { append(&text, 1); return *this; }
  String& operator+=(const String& text) { append(text.c_str(), text.length()); return *this; }
  template<class T, std::enable_if_t<std::is_integral_v<T>, int> = 0>
  String& operator+=(T number) { return *this += std::to_string(number).c_str(); }
};
struct TestSerial {
  bool open = true;
  int writeRoom = 64;
  std::string written;
  explicit operator bool() const { return open; }
  int availableForWrite() const { return writeRoom; }
  size_t write(const uint8_t* data, size_t bytes) {
    written.append(reinterpret_cast<const char*>(data), bytes);
    return bytes;
  }
  template<class T> void print(const T&) {}
  template<class T> void println(const T&) {}
};
inline TestSerial Serial;
