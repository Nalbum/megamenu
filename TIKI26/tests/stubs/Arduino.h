#ifndef STUB_ARDUINO_H
#define STUB_ARDUINO_H
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

typedef uint8_t  byte;
typedef uint16_t word;
typedef bool     boolean;

#define HIGH 1
#define LOW  0
#define INPUT 0
#define OUTPUT 1
#define INPUT_PULLUP 2
#define CHANGE 1
#define RISING 3
#define FALLING 2

#define PROGMEM
class __FlashStringHelper { char c; };
#define F(x) (reinterpret_cast<const __FlashStringHelper*>(x))
#define PSTR(x) x
#define _BV(b) (1UL << (b))

inline uintptr_t pgm_read_word(const void* p) { return *(const uintptr_t*)p; }
inline uint8_t  pgm_read_byte(const void* p) { return *(const uint8_t*)p; }
#define strcpy_P   strcpy
#define strncpy_P  strncpy
#define strcat_P   strcat
#define memcpy_P   memcpy
#define strlen_P   strlen
#define strcmp_P   strcmp

#define min(a,b) ((a)<(b)?(a):(b))
#define max(a,b) ((a)>(b)?(a):(b))
#define constrain(x,a,b) ((x)<(a)?(a):((x)>(b)?(b):(x)))
#define abs(x)   ((x)>0?(x):-(x))

unsigned long millis();
unsigned long micros();
void delay(unsigned long);
void pinMode(int, int);
int  digitalRead(int);
void digitalWrite(int, int);
void analogWrite(int, int);
void attachInterrupt(int, void (*)(void), int);
int  digitalPinToInterrupt(int);
inline void noInterrupts() {}
inline void interrupts() {}

extern volatile uint8_t  TCCR3A, TCCR3B;
extern volatile uint16_t ICR3, OCR3A;
enum { COM3A1 = 7, COM3A0 = 6, WGM33 = 4, WGM32 = 3, WGM31 = 1, WGM30 = 0, CS30 = 0, CS31 = 1, CS32 = 2 };

inline char* dtostrf(double v, signed char w, unsigned char p, char* buf) {
  char fmt[16];
  snprintf(fmt, sizeof(fmt), "%%%d.%df", (int)w, (int)p);
  sprintf(buf, fmt, v);
  return buf;
}

#endif
