#ifndef GARY_TRAIL_H
#define GARY_TRAIL_H

// GaryTrail: Gary's slime trail. A heartbeat that shows where a device has been.
//
// Sends   HEARTBEAT|<device name>|<status>   on an interval, faster while "active".
// bubble-machine does this by hand: every 10 s when idle, every 2 s while blowing.
//
//   GaryTrail trail("bubble-machine");
//   trail.setSender([&](const GaryMessage& m) { return comm.tell("hub", m); });
//   trail.setStatus([]() { return digitalRead(BUBBLE_PIN) ? "BLOWING_BUBBLES" : "IDLE"; });
//   trail.setIntervals(10000, 2000);
//   // loop():
//   trail.setActive(digitalRead(BUBBLE_PIN));
//   trail.loop();
//
// On the receiving side, GaryTrail::parse() reads a heartbeat message.

#include <functional>
#include <string>
#include "GaryMessage.h"
#include "GaryTimers.h"

class GaryTrail {
 public:
  typedef std::function<bool(const GaryMessage&)> Sender;
  typedef std::function<std::string()> StatusFn;

  explicit GaryTrail(const char* deviceName)
      : _name(deviceName), _idleMs(10000), _activeMs(2000), _active(false), _lastSend(0), _armed(true) {}

  void setSender(const Sender& s) { _send = s; }
  void setStatus(const StatusFn& f) { _status = f; }
  void setIntervals(unsigned long idleMs, unsigned long activeMs) {
    _idleMs = idleMs;
    _activeMs = activeMs;
  }
  void setActive(bool active) { _active = active; }

  // Send now regardless of the interval.
  bool beat() {
    if (!_send) return false;
    GaryMessage m;
    m.type = "HEARTBEAT";
    m.command = _name;
    m.data = _status ? _status() : "OK";
    _lastSend = millis();
    _armed = false;
    return _send(m);
  }

  // Call from loop(). The first call sends immediately.
  void loop() {
    unsigned long interval = _active ? _activeMs : _idleMs;
    if (_armed || millis() - _lastSend >= interval) beat();
  }

  // Read a heartbeat. Returns false if the message is not a heartbeat.
  static bool parse(const GaryMessage& m, std::string& device, std::string& status) {
    if (!m.is("HEARTBEAT")) return false;
    device = m.command;
    status = m.data;
    return true;
  }

 private:
  std::string _name;
  unsigned long _idleMs;
  unsigned long _activeMs;
  bool _active;
  unsigned long _lastSend;
  bool _armed;
  Sender _send;
  StatusFn _status;
};

#endif  // GARY_TRAIL_H
