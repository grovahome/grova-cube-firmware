#pragma once

#include <Arduino.h>

namespace founderProfile {
int previewBindings(const String& body, String& output);
int previewImport(const String& body, String& output);
}
