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
// Lookup order: (type, command) first, then (type) alone, then onUnhandled.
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
    Route* typeOnly = nullptr;
    for (size_t i = 0; i < _routes.size(); i++) {
      Route& r = _routes[i];
      if (!equalsIgnoreCase(r.type, msg.type)) continue;
      if (r.hasCommand) {
        if (equalsIgnoreCase(r.command, msg.command)) return fire(r, msg, from);
      } else if (!typeOnly) {
        typeOnly = &r;
      }
    }
    if (typeOnly) return fire(*typeOnly, msg, from);
    if (_unhandled) {
      _unhandled(msg, from);
    }
    return false;
  }

  size_t routeCount() const { return _routes.size(); }

  static bool equalsIgnoreCase(const std::string& a, const std::string& b) {
    if (a.size() != b.size()) return false;
    for (size_t i = 0; i < a.size(); i++) {
      if (lower(a[i]) != lower(b[i])) return false;
    }
    return true;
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

  bool fire(Route& r, const GaryMessage& msg, const GaryMac& from) {
    if (r.throttled && !r.throttle.trigger()) return true;
    if (r.handler) r.handler(msg, from);
    return true;
  }

  static char lower(char c) { return (c >= 'A' && c <= 'Z') ? (char)(c - 'A' + 'a') : c; }

  std::vector<Route> _routes;
  Handler _unhandled;
};

#endif  // GARY_ROUTER_H
