#pragma once
#include <Arduino.h>
#include <unistd.h>
using boolean = bool;
using byte = uint8_t;
#define pgm_read_byte_near(p) (*(p))
inline void yield() { usleep(100); }
inline String operator+(String left, const char* right) { left += right; return left; }
