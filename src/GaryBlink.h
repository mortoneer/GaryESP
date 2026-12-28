#ifndef GARY_BLINK_H
#define GARY_BLINK_H

// GaryBlink: Gary's eye stalks. A non-blocking status LED that knows its own polarity.
// Replaces the delay()-based blinking in button-press and the LED_ON_STATE/LED_OFF_STATE macros.
//
//   GaryBlink led(GARY_LED_PIN, GARY_LED_ACTIVE_LOW);   // board defaults from GaryShell.h
//   led.begin();
//   led.blink(2);            // two blinks, returns immediately
//   led.pulse(50);           // on for 50 ms
//   void loop() { led.loop(); }

#include <Arduino.h>

class GaryBlink {
 public:
  explicit GaryBlink(uint8_t pin, bool activeLow = false)
      : _pin(pin), _activeLow(activeLow), _remaining(0), _onMs(100), _offMs(100),
        _stamp(0), _phaseOn(false), _pulseUntil(0), _pulsing(false) {}

  void begin() {
    pinMode(_pin, OUTPUT);
    off();
  }

  void on() { cancel(); write(true); }
  void off() { cancel(); write(false); }
  void toggle() { cancel(); write(!_lit); }
  bool isOn() const { return _lit; }

  // Blink `count` times. A new call replaces any blink in progress.
  void blink(uint8_t count, unsigned long onMs = 100, unsigned long offMs = 100) {
    cancel();
    if (count == 0) return;
    _remaining = count;
    _onMs = onMs;
    _offMs = offMs;
    _phaseOn = true;
    _stamp = millis();
    write(true);
  }

  // On now, off again after `ms`.
  void pulse(unsigned long ms) {
    cancel();
    write(true);
    _pulsing = true;
    _pulseUntil = millis() + ms;
  }

  bool busy() const { return _remaining > 0 || _pulsing; }

  void loop() {
    unsigned long now = millis();
    if (_pulsing && (long)(now - _pulseUntil) >= 0) {
      _pulsing = false;
      write(false);
      return;
    }
    if (_remaining == 0) return;
    if (_phaseOn && now - _stamp >= _onMs) {
      write(false);
      _phaseOn = false;
      _stamp = now;
      if (--_remaining == 0) return;
    } else if (!_phaseOn && now - _stamp >= _offMs) {
      write(true);
      _phaseOn = true;
      _stamp = now;
    }
  }

 private:
  void cancel() { _remaining = 0; _pulsing = false; }
  void write(bool lit) {
    _lit = lit;
    digitalWrite(_pin, (lit != _activeLow) ? HIGH : LOW);
  }

  uint8_t _pin;
  bool _activeLow;
  bool _lit = false;
  uint8_t _remaining;
  unsigned long _onMs, _offMs, _stamp;
  bool _phaseOn;
  unsigned long _pulseUntil;
  bool _pulsing;
};

#endif  // GARY_BLINK_H
