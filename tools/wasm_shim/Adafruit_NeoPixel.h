#pragma once
#include <stdint.h>
#define NEO_RGB 0
#define NEO_KHZ800 0
struct Adafruit_NeoPixel {
  Adafruit_NeoPixel(int, int, int) {}
  void begin() {} void clear() {} void show() {} void updateLength(int) {}
  void setPixelColor(int, uint8_t, uint8_t, uint8_t) {}
};
