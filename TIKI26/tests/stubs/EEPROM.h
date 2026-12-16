#ifndef STUB_EEPROM_H
#define STUB_EEPROM_H
#include <Arduino.h>
struct EEPROMClass {
  static const unsigned LENGTH = 4096;
  unsigned char mem[LENGTH];
  EEPROMClass() { for (unsigned i = 0; i < LENGTH; i++) mem[i] = 0xFF; }
  uint8_t read(int a) { return (a >= 0 && a < (int)LENGTH) ? mem[a] : (uint8_t)0xFF; }
  void write(int a, uint8_t v) { if (a >= 0 && a < (int)LENGTH) mem[a] = v; }
  void update(int a, uint8_t v) { if (read(a) != v) write(a, v); }
  int length() { return (int)LENGTH; }
  template <typename T> T& get(int a, T& v) {
    unsigned char* p = (unsigned char*)&v;
    for (unsigned i = 0; i < sizeof(T); i++) p[i] = read(a + (int)i);
    return v;
  }
  template <typename T> const T& put(int a, const T& v) {
    const unsigned char* p = (const unsigned char*)&v;
    for (unsigned i = 0; i < sizeof(T); i++) update(a + (int)i, p[i]);
    return v;
  }
};
extern EEPROMClass EEPROM;
#endif
