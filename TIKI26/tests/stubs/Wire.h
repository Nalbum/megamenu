// Stub Wire (tests PC) : bus vide, aucun appareil repond.
#ifndef WIRE_STUB_H
#define WIRE_STUB_H
#include <cstddef>
#include <cstdint>

class TwoWire {
public:
  void begin() {}
  void beginTransmission(uint8_t) {}
  uint8_t endTransmission(bool = true) { return 0; }
  size_t write(uint8_t) { return 1; }
  uint8_t requestFrom(uint8_t, uint8_t) { return 0; }
  int available() { return 0; }
  int read() { return -1; }
};
static TwoWire Wire;   // no-op : une instance par TU suffit (aucun etat)
#endif
