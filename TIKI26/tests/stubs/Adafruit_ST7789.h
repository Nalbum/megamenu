#ifndef STUB_ST7789_H
#define STUB_ST7789_H
#include <Adafruit_GFX.h>
#include <SPI.h>
class Adafruit_ST7789 : public Adafruit_GFX {
public:
  Adafruit_ST7789(int8_t, int8_t, int8_t) {}
  void init(uint16_t, uint16_t, uint8_t) {}
  void setRotation(uint8_t) {}
  void setSPISpeed(uint32_t) {}
  void enableDisplay(bool) {}
  void enableSleep(bool) {}
  void enableTearing(bool) {}
  void invertDisplay(bool) {}
  void setAddrWindow(uint16_t, uint16_t, uint16_t, uint16_t) {}
  void pushColors(uint16_t*, uint16_t, bool) {}
};
#endif
