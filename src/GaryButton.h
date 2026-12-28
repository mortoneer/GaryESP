#ifndef GARY_BUTTON_H
#define GARY_BUTTON_H

// GaryButton: the buttons on Mermaid Man's console.
//
//   GaryButton       one debounced button with onPress / onRelease / onLongPress
//   GaryButtonBank   many buttons, plus "layers" (button-press calls them universes):
//                    the same physical button does a different thing per layer.
//                    GaryButtonBank(false) makes every button active-high (external pull-down).
//   GaryKeypad       matrix keypad scanner with per-key debounce
//
// Wiring: the default is active-low with INPUT_PULLUP (button between pin and GND).
// INPUT_PULLDOWN is deliberately not offered; it works poorly on the ESP32. For an active-high
// button use an external pull-down resistor and pass activeLow=false (pin mode is plain INPUT).

#include <Arduino.h>
#include <functional>
#include <map>
#include <vector>
#include "GaryTimers.h"

class GaryButton {
 public:
  typedef std::function<void()> Callback;

  GaryButton(uint8_t pin, unsigned long debounceMs = 50, bool activeLow = true)
      : _pin(pin), _activeLow(activeLow), _debounce(debounceMs), _down(false),
        _downSince(0), _longMs(0), _longFired(false) {
    _debounce.onDetected([this]() {
      _down = true;
      _downSince = millis();
      _longFired = false;
      if (_onPress) _onPress();
    });
    _debounce.onCleared([this]() {
      _down = false;
      if (_onRelease) _onRelease();
    });
  }

  // Safe to call before or after setup(); sets the pin mode.
  void begin() { pinMode(_pin, _activeLow ? INPUT_PULLUP : INPUT); }

  GaryButton& onPress(const Callback& cb) { _onPress = cb; return *this; }
  GaryButton& onRelease(const Callback& cb) { _onRelease = cb; return *this; }

  // Fires once while the button is still held after holdMs.
  GaryButton& onLongPress(unsigned long holdMs, const Callback& cb) {
    _longMs = holdMs;
    _onLong = cb;
    return *this;
  }

  bool isDown() const { return _down; }
  uint8_t pin() const { return _pin; }

  // Read the pin and update. Call every loop().
  void update() { feed(digitalRead(_pin) == (_activeLow ? LOW : HIGH)); }

  // Same as update() but with the reading supplied (for tests, or inputs that are not a pin).
  void feed(bool pressed) {
    _debounce.update(pressed);
    if (_down && !_longFired && _longMs && _onLong && millis() - _downSince >= _longMs) {
      _longFired = true;
      _onLong();
    }
  }

 private:
  uint8_t _pin;
  bool _activeLow;
  GaryDebounce _debounce;
  bool _down;
  unsigned long _downSince;
  unsigned long _longMs;
  bool _longFired;
  Callback _onPress;
  Callback _onRelease;
  Callback _onLong;
};

// ---------------------------------------------------------------------------------------

class GaryButtonBank {
 public:
  typedef std::function<void()> Action;
  typedef std::function<void(uint8_t pin, uint8_t layer)> AnyHandler;

  // activeLow=true: buttons wired to GND with INPUT_PULLUP. false: active-high with an external pull-down.
  explicit GaryButtonBank(bool activeLow = true) : _layer(1), _activeLow(activeLow) {}
  ~GaryButtonBank() {
    for (size_t i = 0; i < _entries.size(); i++) delete _entries[i];
  }

  // Not copyable: button callbacks hold a pointer back to the bank.
  GaryButtonBank(const GaryButtonBank&) = delete;
  GaryButtonBank& operator=(const GaryButtonBank&) = delete;

  // Register a button and its action for a layer. Call again with the same pin and another
  // layer to give the button a second meaning.
  GaryButtonBank& bind(uint8_t pin, uint8_t layer, const Action& action, unsigned long debounceMs = 50) {
    Entry* e = find(pin);
    if (!e) {
      e = new Entry(pin, debounceMs, _activeLow);
      _entries.push_back(e);
      uint8_t p = pin;
      e->button.onPress([this, p]() { pressed(p); });
    }
    e->actions[layer] = action;
    return *this;
  }

  // This button does nothing on `layer`, and does not fall back to its "any layer" action either.
  // onAnyPress still sees the press (for logging).
  GaryButtonBank& bindNone(uint8_t pin, uint8_t layer, unsigned long debounceMs = 50) {
    return bind(pin, layer, Action(), debounceMs);
  }

  // Same action on every layer (use layer 0 as "any").
  GaryButtonBank& bind(uint8_t pin, const Action& action, unsigned long debounceMs = 50) {
    return bind(pin, 0, action, debounceMs);
  }

  // Pins that switch layers. Switching happens immediately; the callback can blink an LED.
  GaryButtonBank& bindLayerSwitch(uint8_t pin, uint8_t layer, const std::function<void(uint8_t)>& onSwitch = nullptr,
                                  unsigned long debounceMs = 50) {
    return bind(pin, 255, [this, layer, onSwitch]() {
      _layer = layer;
      if (onSwitch) onSwitch(layer);
    }, debounceMs);
  }

  // Called for every press of an action button, after the layer's action. Layer-switch
  // buttons do not trigger it. Handy for logging.
  void onAnyPress(const AnyHandler& cb) { _any = cb; }

  void setLayer(uint8_t layer) { _layer = layer; }
  uint8_t layer() const { return _layer; }

  void begin() {
    for (size_t i = 0; i < _entries.size(); i++) _entries[i]->button.begin();
  }
  void loop() {
    for (size_t i = 0; i < _entries.size(); i++) _entries[i]->button.update();
  }

  // Test hook: simulate a reading on a pin.
  void feed(uint8_t pin, bool pressed) {
    Entry* e = find(pin);
    if (e) e->button.feed(pressed);
  }

 private:
  struct Entry {
    GaryButton button;
    std::map<uint8_t, Action> actions;
    Entry(uint8_t pin, unsigned long ms, bool activeLow) : button(pin, ms, activeLow) {}
  };

  Entry* find(uint8_t pin) {
    for (size_t i = 0; i < _entries.size(); i++)
      if (_entries[i]->button.pin() == pin) return _entries[i];
    return nullptr;
  }

  void pressed(uint8_t pin) {
    Entry* e = find(pin);
    if (!e) return;
    // Layer switches (255) always apply. Otherwise the current layer wins, then "any" (0).
    std::map<uint8_t, Action>::iterator sw = e->actions.find(255);
    if (sw != e->actions.end()) {
      if (sw->second) sw->second();
      return;  // a layer switch is not an action press
    }
    std::map<uint8_t, Action>::iterator it = e->actions.find(_layer);
    if (it == e->actions.end()) it = e->actions.find(0);
    if (it != e->actions.end() && it->second) it->second();
    if (_any) _any(pin, _layer);
  }

  std::vector<Entry*> _entries;
  uint8_t _layer;
  bool _activeLow;
  AnyHandler _any;
};

// ---------------------------------------------------------------------------------------

// Matrix keypad. Columns are driven HIGH one at a time and rows are read, so rows need
// external pull-down resistors (as in the button-matrix project). Set activeLow=true to
// drive columns LOW and read rows with INPUT_PULLUP instead; no resistors needed.
class GaryKeypad {
 public:
  typedef std::function<void(char key)> KeyHandler;
  typedef std::function<void(uint8_t& row, uint8_t& col)> Transform;

  // `keys` is rows*cols characters, row-major.
  GaryKeypad(const uint8_t* rowPins, uint8_t rows, const uint8_t* colPins, uint8_t cols,
             const char* keys, bool activeLow = false, unsigned long debounceMs = 50)
      : _rowPins(rowPins), _colPins(colPins), _rows(rows), _cols(cols), _keys(keys),
        _activeLow(activeLow), _debounceMs(debounceMs), _candidate(0), _stamp(0), _state(Idle) {}

  void begin() {
    for (uint8_t r = 0; r < _rows; r++) pinMode(_rowPins[r], _activeLow ? INPUT_PULLUP : INPUT);
    for (uint8_t c = 0; c < _cols; c++) {
      pinMode(_colPins[c], OUTPUT);
      digitalWrite(_colPins[c], _activeLow ? HIGH : LOW);
    }
  }

  void onKey(const KeyHandler& cb) { _onKey = cb; }

  // Remap physical (row, col) to the logical position. Use when the pad is mounted rotated.
  // Example for a keypad rotated 90 degrees left on a 4x4: [](uint8_t& r, uint8_t& c){ uint8_t pr=r; r=c; c=3-pr; }
  void setTransform(const Transform& t) { _transform = t; }

  // Call every loop(). Fires onKey once per press and returns the key (or 0).
  char loop() {
    char key = scan();
    char fired = 0;
    switch (_state) {
      case Idle:
        if (key) { _candidate = key; _stamp = millis(); _state = Settling; }
        break;
      case Settling:
        if (millis() - _stamp >= _debounceMs) {
          if (key == _candidate) { fired = key; _state = Held; }
          else _state = Idle;
        }
        break;
      case Held:
        if (!key) _state = Idle;
        break;
    }
    if (fired && _onKey) _onKey(fired);
    return fired;
  }

 private:
  enum State { Idle, Settling, Held };

  char scan() {
    int level = _activeLow ? LOW : HIGH;
    for (uint8_t c = 0; c < _cols; c++) {
      digitalWrite(_colPins[c], level);
      delayMicroseconds(50);
      for (uint8_t r = 0; r < _rows; r++) {
        if (digitalRead(_rowPins[r]) == level) {
          digitalWrite(_colPins[c], !level);
          uint8_t lr = r, lc = c;
          if (_transform) _transform(lr, lc);
          return _keys[lr * _cols + lc];
        }
      }
      digitalWrite(_colPins[c], !level);
    }
    return 0;
  }

  const uint8_t* _rowPins;
  const uint8_t* _colPins;
  uint8_t _rows, _cols;
  const char* _keys;
  bool _activeLow;
  unsigned long _debounceMs;
  char _candidate;
  unsigned long _stamp;
  State _state;
  KeyHandler _onKey;
  Transform _transform;
};

#endif  // GARY_BUTTON_H
