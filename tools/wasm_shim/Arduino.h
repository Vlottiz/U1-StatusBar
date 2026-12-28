#pragma once
// Just enough Arduino to compile src/effects.cpp for the browser.
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <algorithm>
using std::min; using std::max;
#ifndef PI
#define PI 3.1415926535897932384626433832795
#endif
#define constrain(x, a, b) ((x) < (a) ? (a) : ((x) > (b) ? (b) : (x)))
struct String { String() {} String(const char *) {} size_t length() const { return 0; } const char *c_str() const { return ""; } };
extern uint32_t g_now;
static inline uint32_t millis() { return g_now; }
static inline uint32_t esp_random() { return 0x5bd1e995; }
