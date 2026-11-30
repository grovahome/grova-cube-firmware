#pragma once
#include <Arduino.h>
namespace founderHistory {
void begin();
void loop();
String json();
int dailyJson(const String& source, const String& signal, String& output);
int monthlyJson(const String& source, const String& signal, String& output);
int weeklyJson(const String& source, const String& signal, String& output);
int summaryJson(const String& source, const String& signal, const String& minutes, const String& lower,
                const String& upper, String& output, const String& lightThreshold = "");
}  // namespace founderHistory
