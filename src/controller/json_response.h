#pragma once

#include <Arduino.h>
#include <ArduinoJson.h>

namespace founderJson {

// The ArduinoJson String writer replaces the destination and hides a failed final flush.
class BufferedWriter {
 public:
  explicit BufferedWriter(String& output, bool skipOpeningBrace)
      : output_(output), skipOpeningBrace_(skipOpeningBrace) {}

  size_t write(uint8_t byte) {
    if (skipOpeningBrace_) {
      skipOpeningBrace_ = false;
      ok_ = byte == '{';
      return ok_ ? 1 : 0;
    }
    if (!ok_ || (size_ == Capacity && !flush())) return 0;
    buffer_[size_++] = char(byte);
    return 1;
  }

  size_t write(const uint8_t* bytes, size_t size) {
    size_t written = 0;
    while (written < size && write(bytes[written])) ++written;
    return written;
  }

  bool flush() {
    if (size_) {
      buffer_[size_] = '\0';
      ok_ = output_.concat(buffer_, size_);
      size_ = 0;
    }
    return ok_;
  }

 private:
  static constexpr size_t Capacity = 64;
  String& output_;
  char buffer_[Capacity + 1];
  size_t size_ = 0;
  bool ok_ = true;
  bool skipOpeningBrace_;
};

enum class ObjectLayout { Whole, Members };

inline bool appendObject(String& output, const JsonDocument& document,
                         ObjectLayout layout = ObjectLayout::Whole) {
  const bool members = layout == ObjectLayout::Members;
  if (document.overflowed() || !document.is<JsonObjectConst>() || (members && !document.size())) {
    return false;
  }
  const size_t start = output.length();
  BufferedWriter writer(output, members);
  const size_t written = serializeJson(document, writer);
  if (!writer.flush() || written < 2 || output.length() != start + written - members ||
      output[output.length() - 1] != '}') {
    return false;
  }
  if (members) output.remove(output.length() - 1);
  return true;
}

inline bool writeBoundedObject(String& output, const JsonDocument& document, size_t maximumBytes) {
  if (document.overflowed()) return false;
  const size_t length = measureJson(document);
  if (length > maximumBytes) return false;
  output = "";
  if (output.reserve(length) && appendObject(output, document)) return true;
  output = static_cast<const char*>(nullptr);
  return false;
}

}  // namespace founderJson
