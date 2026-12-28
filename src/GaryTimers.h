#ifndef GARY_TIMERS_H
#define GARY_TIMERS_H

// GaryTimers: snail pace. Non-blocking timing helpers. All use unsigned subtraction,
// so they survive the millis() rollover (about every 49 days).
//
//   GaryEvery     "do this every N ms"                 (was GaryTimer::ready / run)
//   GaryThrottle  "at most once per N ms, first call goes through"
//   GaryDebounce  leading edge: fire on first press, ignore bounce for N ms after release
//   GarySettle    trailing edge: fire once the input has been stable for N ms
//   GaryOneShot   "N ms from now, once"                (LED off after 50 ms, etc.)

#include <Arduino.h>
#include <functional>

class GaryEvery {
 public:
  explicit GaryEvery(unsigned long intervalMs = 1000) : _interval(intervalMs), _last(millis()) {}

  void setInterval(unsigned long ms) { _interval = ms; }
  unsigned long interval() const { return _interval; }
  void reset() { _last = millis(); }

  // True once per interval.
  bool ready() {
    unsigned long now = millis();
    if (now - _last >= _interval) {
      _last = now;
      return true;
    }
    return false;
  }

  void run(const std::function<void()>& fn) {
    if (ready()) fn();
  }

 private:
  unsigned long _interval;
  unsigned long _last;
};

class GaryThrottle {
 public:
  explicit GaryThrottle(unsigned long delayMs = 200) : _delay(delayMs), _last(0), _armed(true) {}

  void setDelay(unsigned long ms) { _delay = ms; }
  unsigned long delay() const { return _delay; }

  // True if the action may run now. The first call after construction or reset() always passes,
  // even in the first seconds after boot.
  bool trigger() {
    unsigned long now = millis();
    if (_armed || now - _last >= _delay) {
      _armed = false;
      _last = now;
      return true;
    }
    return false;
  }

  void run(const std::function<void()>& fn) {
    if (trigger()) fn();
  }

  // Let the next trigger() pass immediately.
  void reset() { _armed = true; }

  // Start the cooldown now without running anything.
  void restart() {
    _armed = false;
    _last = millis();
  }

 private:
  unsigned long _delay;
  unsigned long _last;
  bool _armed;
};

class GaryDebounce {
 public:
  explicit GaryDebounce(unsigned long cooldownMs = 50)
      : _cooldown(cooldownMs), _state(Idle), _stamp(0) {}

  void setDelay(unsigned long ms) { _cooldown = ms; }
  void onDetected(const std::function<void()>& cb) { _onDetected = cb; }
  void onCleared(const std::function<void()>& cb) { _onCleared = cb; }

  bool isActive() const { return _state == Pressed; }

  // Call every loop with the raw input (true = active). Returns true on the loop where the
  // input is first detected.
  bool update(bool raw) {
    unsigned long now = millis();
    switch (_state) {
      case Idle:
        if (raw) {
          _state = Pressed;
          if (_onDetected) _onDetected();
          return true;
        }
        break;
      case Pressed:
        if (!raw) {
          _state = Cooldown;
          _stamp = now;
          if (_onCleared) _onCleared();
        }
        break;
      case Cooldown:
        if (now - _stamp >= _cooldown) _state = Idle;
        break;
    }
    return false;
  }

 private:
  enum State { Idle, Pressed, Cooldown };
  unsigned long _cooldown;
  State _state;
  unsigned long _stamp;
  std::function<void()> _onDetected;
  std::function<void()> _onCleared;
};

class GarySettle {
 public:
  explicit GarySettle(unsigned long stableMs = 50)
      : _stable(stableMs), _last(false), _stamp(0), _fired(false) {}

  void setDelay(unsigned long ms) { _stable = ms; }

  // True once, after `raw` has been true for stableMs without changing.
  bool update(bool raw) {
    unsigned long now = millis();
    if (raw != _last) {
      _last = raw;
      _stamp = now;
      _fired = false;
    }
    if (raw && !_fired && now - _stamp >= _stable) {
      _fired = true;
      return true;
    }
    return false;
  }

 private:
  unsigned long _stable;
  bool _last;
  unsigned long _stamp;
  bool _fired;
};

class GaryOneShot {
 public:
  GaryOneShot() : _due(0), _running(false) {}

  void start(unsigned long ms) {
    _due = millis() + ms;
    _running = true;
  }
  void cancel() { _running = false; }
  bool running() const { return _running; }

  // True exactly once, when the time is up.
  bool expired() {
    if (_running && (long)(millis() - _due) >= 0) {
      _running = false;
      return true;
    }
    return false;
  }

 private:
  unsigned long _due;
  bool _running;
};

#endif  // GARY_TIMERS_H
