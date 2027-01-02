#pragma once

#include <cstdlib>
#include <sys/time.h>
#include <time.h>

void sntp_set_time_sync_notification_cb(void (*callback)(timeval*));
void configTzTime(const char*, const char*);
time_t testClockTime(time_t*);
int testClockSetTime(const timeval*, const void*);
int testClockSetEnv(const char*, const char*, int);
void testClockApplyTimezone();
tm* testClockLocaltime(const time_t*, tm*);

#define time testClockTime
#define settimeofday testClockSetTime
#define setenv testClockSetEnv
#define tzset testClockApplyTimezone
#define localtime_r testClockLocaltime
