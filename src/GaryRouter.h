#ifndef GARY_ROUTER_H
#define GARY_ROUTER_H

// GaryRouter: the Krusty Krab order window. Hand it a message and it finds the right handler.
// Replaces the strcmp/sscanf chains and hand-rolled std::map<String, action> tables.
//
//   router.on("BUBBLES", "START_BLOWING", [](const GaryMessage& m, const GaryMac& from) { ... });
//   router.on("ON_AIR_SIGN", [](const GaryMessage& m, const GaryMac&) { /* any command */ });
//   router.on("SCOREBOARD", "SET_FROM_JSON", handler, 100);   // at most once per 100 ms
//   router.onUnhandled([](const GaryMessage& m, const GaryMac&) { ... });
//
// Lookup order: routes for (type, command) first; if none match, routes for (type) alone;
// if none match, onUnhandled. Every route in the winning group runs, in the order they were
// registered, so two on("AUDIO", ...) handlers both fire.
// Type and command compare case-insensitively, so "KAREN|Rainbow" matches "rainbow".

#include <functional>
#include <string>
#include <vector>
#include "GaryMac.h"
#include "GaryMessage.h"
#include "GaryTimers.h"

class GaryRouter {
 public:
  typedef std::function<void(const GaryMessage&, const GaryMac&)> Handler;

  // Handle every command of a type.
  GaryRouter& on(const char* type, const Handler& handler, unsigned long throttleMs = 0) {
    return add(type, nullptr, handler, throttleMs);
  }

  // Handle one command of a type. throttleMs > 0 drops repeats arriving faster than that.
  GaryRouter& on(const char* type, const char* command, const Handler& handler,
                 unsigned long throttleMs = 0) {
    return add(type, command, handler, throttleMs);
  }

  GaryRouter& onUnhandled(const Handler& handler) {
    _unhandled = handler;
    return *this;
  }

  // Returns true if a route matched (even if its throttle swallowed the call).
  bool dispatch(const GaryMessage& msg, const GaryMac& from) {
    bool matched = false;
    for (size_t i = 0; i < _routes.size(); i++) {
      Route& r = _routes[i];
      if (r.hasCommand && equalsIgnoreCase(r.type, msg.type) && equalsIgnoreCase(r.command, msg.command)) {
        matched = true;
        fire(r, msg, from);
      }
    }
    if (matched) return true;
    for (size_t i = 0; i < _routes.size(); i++) {
      Route& r = _routes[i];
      if (!r.hasCommand && equalsIgnoreCase(r.type, msg.type)) {
        matched = true;
        fire(r, msg, from);
      }
    }
    if (matched) return true;
    if (_unhandled) _unhandled(msg, from);
    return false;
  }

  size_t routeCount() const { return _routes.size(); }

  static bool equalsIgnoreCase(const std::string& a, const std::string& b) {
    return GaryMessage::equalsIgnoreCase(a, b);
  }

 private:
  struct Route {
    std::string type;
    std::string command;
    bool hasCommand;
    Handler handler;
    GaryThrottle throttle;
    bool throttled;
  };

  GaryRouter& add(const char* type, const char* command, const Handler& handler,
                  unsigned long throttleMs) {
    Route r;
    r.type = type;
    r.hasCommand = command != nullptr;
    if (command) r.command = command;
    r.handler = handler;
    r.throttled = throttleMs > 0;
    r.throttle.setDelay(throttleMs);
    _routes.push_back(r);
    return *this;
  }

  void fire(Route& r, const GaryMessage& msg, const GaryMac& from) {
    if (r.throttled && !r.throttle.trigger()) return;
    if (r.handler) r.handler(msg, from);
  }

  std::vector<Route> _routes;
  Handler _unhandled;
};

#endif  // GARY_ROUTER_H
