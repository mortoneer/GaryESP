// Minimal Arduino stand-in so Gary's pure-logic modules can be unit tested on a laptop.
#ifndef ARDUINO_STUB_H
#define ARDUINO_STUB_H

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define HIGH 1
#define LOW 0
#define INPUT 0
#define OUTPUT 1
#define INPUT_PULLUP 2

// Tests move time by hand.
inline unsigned long& stubNow() {
  static unsigned long t = 100000;
  return t;
}
inline unsigned long millis() { return stubNow(); }
inline void stubAdvance(unsigned long ms) { stubNow() += ms; }
inline void stubSetTime(unsigned long ms) { stubNow() = ms; }

inline uint8_t* stubPins() {
  static uint8_t pins[64] = {0};
  return pins;
}
inline void pinMode(uint8_t, uint8_t) {}
inline void digitalWrite(uint8_t pin, uint8_t v) { stubPins()[pin] = v; }
inline int digitalRead(uint8_t pin) { return stubPins()[pin]; }
inline void delayMicroseconds(unsigned) {}

#endif
