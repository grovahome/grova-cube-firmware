#pragma once

#include <Arduino.h>

namespace founderProfile {
constexpr size_t MaxProfileBytes = 12 * 1024;
constexpr size_t MaxImportBytes = 14 * 1024;
int previewBindings(const String& body, String& output);
int previewImport(const String& body, String& output);
}
