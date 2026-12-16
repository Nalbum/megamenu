#ifndef STUB_GFX_H
#define STUB_GFX_H
#include <Arduino.h>
class Adafruit_GFX {
public:
  void drawPixel(int16_t, int16_t, uint16_t) {}
  void drawLine(int16_t, int16_t, int16_t, int16_t, uint16_t) {}
  void drawFastHLine(int16_t, int16_t, int16_t, uint16_t) {}
  void drawFastVLine(int16_t, int16_t, int16_t, uint16_t) {}
  void fillRect(int16_t, int16_t, int16_t, int16_t, uint16_t) {}
  void drawRect(int16_t, int16_t, int16_t, int16_t, uint16_t) {}
  void fillScreen(uint16_t) {}
  void drawCircle(int16_t, int16_t, int16_t, uint16_t) {}
  void fillCircle(int16_t, int16_t, int16_t, uint16_t) {}
  void drawCircleHelper(int16_t, int16_t, int16_t, uint16_t) {}
  void fillCircleHelper(int16_t, int16_t, int16_t, int16_t, int16_t, uint16_t) {}
  void drawTriangle(int16_t, int16_t, int16_t, int16_t, int16_t, int16_t, uint16_t) {}
  void fillTriangle(int16_t, int16_t, int16_t, int16_t, int16_t, int16_t, uint16_t) {}
  void drawRoundRect(int16_t, int16_t, int16_t, int16_t, int16_t, uint16_t) {}
  void fillRoundRect(int16_t, int16_t, int16_t, int16_t, int16_t, uint16_t) {}
  void drawEllipse(int16_t, int16_t, int16_t, int16_t, uint16_t) {}
  void fillEllipse(int16_t, int16_t, int16_t, int16_t, uint16_t) {}
  void setFont(const void*) {}
  void setTextSize(uint8_t) {}
  void setTextColor(uint16_t) {}
  void setTextColor(uint16_t, uint16_t) {}
  void setCursor(int16_t, int16_t) {}
  int16_t getCursorX() const { return 0; }
  int16_t getCursorY() const { return 0; }
  template <typename T> void print(T) {}
  template <typename T> void println(T) {}
};
#endif
