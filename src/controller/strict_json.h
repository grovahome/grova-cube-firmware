#pragma once

#include <Arduino.h>
#include <ArduinoJson.h>
#include <initializer_list>

namespace founderJson {
inline bool allowedKeys(JsonObjectConst object, std::initializer_list<const char*> keys) {
  for (const auto item : object) {
    bool allowed = false;
    for (const char* key : keys) allowed |= item.key() == key;
    if (!allowed) return false;
  }
  return true;
}

namespace strictDetail {
inline bool jsonWhitespace(char byte) {
  return byte == ' ' || byte == '\t' || byte == '\r' || byte == '\n';
}

inline bool asciiDigit(char byte) { return byte >= '0' && byte <= '9'; }

inline const char* afterDigits(const char* cursor, const char* end) {
  while (cursor != end && asciiDigit(*cursor)) ++cursor;
  return cursor;
}

inline const char* jsonNumberEnd(const char* cursor, const char* end) {
  if (*cursor == '-') ++cursor;
  if (cursor == end || !asciiDigit(*cursor)) return nullptr;
  cursor = *cursor == '0' ? cursor + 1 : afterDigits(cursor, end);

  if (cursor != end && *cursor == '.') {
    const char* fraction = cursor + 1;
    cursor = afterDigits(fraction, end);
    if (cursor == fraction) return nullptr;
  }
  if (cursor != end && (*cursor == 'e' || *cursor == 'E')) {
    ++cursor;
    if (cursor != end && (*cursor == '+' || *cursor == '-')) ++cursor;
    const char* exponent = cursor;
    cursor = afterDigits(exponent, end);
    if (cursor == exponent) return nullptr;
  }
  if (cursor != end && !jsonWhitespace(*cursor) && *cursor != ',' && *cursor != ']' && *cursor != '}') {
    return nullptr;
  }
  return cursor;
}

inline int readHexQuad(const char*& cursor, const char* end) {
  if (end - cursor < 4) return -1;
  int value = 0;
  for (unsigned i = 0; i < 4; ++i) {
    const char byte = *cursor++;
    int digit;
    if (asciiDigit(byte)) digit = byte - '0';
    else if (byte >= 'a' && byte <= 'f') digit = byte - 'a' + 10;
    else if (byte >= 'A' && byte <= 'F') digit = byte - 'A' + 10;
    else return -1;
    value = value * 16 + digit;
  }
  return value;
}

inline const char* jsonEscapeEnd(const char* cursor, const char* end) {
  if (++cursor == end) return nullptr;
  switch (*cursor++) {
    case '"':
    case '\\':
    case '/':
    case 'b':
    case 'f':
    case 'n':
    case 'r':
    case 't':
      return cursor;
    case 'u':
      break;
    default:
      return nullptr;
  }
  const int unit = readHexQuad(cursor, end);
  if (unit < 0 || (unit >= 0xDC00 && unit <= 0xDFFF)) return nullptr;
  if (unit < 0xD800 || unit > 0xDBFF) return cursor;
  if (end - cursor < 2 || cursor[0] != '\\' || cursor[1] != 'u') return nullptr;
  cursor += 2;
  const int low = readHexQuad(cursor, end);
  return low >= 0xDC00 && low <= 0xDFFF ? cursor : nullptr;
}

inline const char* utf8ScalarEnd(const char* cursor, const char* end) {
  const auto lead = static_cast<uint8_t>(*cursor++);
  if (lead < 0x80) return cursor;
  if (lead < 0xC2 || lead > 0xF4) return nullptr;
  const size_t remaining = lead < 0xE0 ? 1 : lead < 0xF0 ? 2 : 3;
  if (size_t(end - cursor) < remaining) return nullptr;
  // These leading bytes constrain the first continuation of a Unicode scalar.
  const auto first = static_cast<uint8_t>(*cursor);
  if ((lead == 0xE0 && first < 0xA0) || (lead == 0xED && first > 0x9F) ||
      (lead == 0xF0 && first < 0x90) || (lead == 0xF4 && first > 0x8F)) return nullptr;
  for (size_t offset = 0; offset < remaining; ++offset) {
    if ((static_cast<uint8_t>(*cursor++) & 0xC0) != 0x80) return nullptr;
  }
  return cursor;
}

class ObjectReader {
 public:
  ObjectReader(const char* data, size_t length)
      : current_(data), end_(data + length), checkedThrough_(data) {}

  int read() {
    if (current_ == end_) return -1;
    if (current_ < checkedThrough_) return static_cast<uint8_t>(*current_++);
    const char byte = *current_;
    if (inString_) {
      if (static_cast<uint8_t>(byte) < 0x20) return -1;
      if (byte == '\\') {
        const char* escapeEnd = jsonEscapeEnd(current_, end_);
        if (!escapeEnd) return -1;
        checkedThrough_ = escapeEnd;
      } else if (byte == '"') {
        inString_ = false;
        afterString_ = true;
      } else if (static_cast<uint8_t>(byte) >= 0x80) {
        const char* scalarEnd = utf8ScalarEnd(current_, end_);
        if (!scalarEnd) return -1;
        checkedThrough_ = scalarEnd;
      }
    } else if (!jsonWhitespace(byte)) {
      // Keep invalid bytes unread so the trailing-byte check also rejects them.
      if (byte == '\'' || (byte == ':' && !afterString_)) return -1;
      if (byte == ':') ++memberCount_;
      if (asciiDigit(byte) || byte == '-' || byte == '+' || byte == '.') {
        const char* numberEnd = jsonNumberEnd(current_, end_);
        if (!numberEnd) return -1;
        checkedThrough_ = numberEnd;
      }
      afterString_ = false;
      inString_ = byte == '"';
    }
    ++current_;
    return static_cast<uint8_t>(byte);
  }

  size_t memberCount() const { return memberCount_; }

  bool onlyWhitespaceRemains() const {
    for (const char* byte = current_; byte != end_; ++byte) {
      if (!jsonWhitespace(*byte)) return false;
    }
    return true;
  }

 private:
  const char* current_;
  const char* end_;
  const char* checkedThrough_;
  size_t memberCount_ = 0;
  bool inString_ = false;
  bool afterString_ = false;
};

inline size_t countObjectMembers(JsonVariantConst value) {
  if (value.is<JsonObjectConst>()) {
    const auto object = value.as<JsonObjectConst>();
    size_t count = object.size();
    for (const auto member : object) count += countObjectMembers(member.value());
    return count;
  }
  size_t count = 0;
  for (const auto item : value.as<JsonArrayConst>()) count += countObjectMembers(item);
  return count;
}
}  // namespace strictDetail

inline bool readStrictObject(const char* data, size_t length, JsonDocument& document,
                             uint8_t depth = ARDUINOJSON_DEFAULT_NESTING_LIMIT) {
  if (!data || !length) return false;
  strictDetail::ObjectReader reader(data, length);
  // ArduinoJson merges repeated keys. The raw count must match the decoded tree.
  return !deserializeJson(document, reader, DeserializationOption::NestingLimit(depth)) &&
         document.is<JsonObjectConst>() && reader.onlyWhitespaceRemains() &&
         reader.memberCount() == strictDetail::countObjectMembers(document.as<JsonVariantConst>());
}

inline bool readStrictObject(const String& body, JsonDocument& document,
                             uint8_t depth = ARDUINOJSON_DEFAULT_NESTING_LIMIT) {
  return readStrictObject(body.c_str(), body.length(), document, depth);
}
}  // namespace founderJson
