#ifndef GARY_MOOD_H
#define GARY_MOOD_H

// GaryMood: Gary's moods. A small state machine with named states and enter/update/exit hooks.
// Replaces the enum + switch(enter...) + switch(update...) boilerplate in karen-leds, and the
// string<->enum conversion helpers in KarenComm.
//
//   GaryMood mood;
//   mood.add("quiet",   {enterQuiet,   updateQuiet});
//   mood.add("yelling", {enterYelling, updateYelling, exitYelling});
//   mood.set("quiet");
//   // loop(): mood.loop();
//
// Names are case-insensitive. To let messages drive the mood ("KAREN|rainbow"):
//
//   mood.bind(comm.router(), "KAREN");
//
// Set a fallback with mood.setUnknownHandler() for names nobody registered.

#include <functional>
#include <map>
#include <string>
#include "GaryRouter.h"

class GaryMood {
 public:
  typedef std::function<void()> Hook;

  struct Hooks {
    Hook enter;
    Hook update;
    Hook exit;
    Hooks() {}
    Hooks(Hook e, Hook u = nullptr, Hook x = nullptr) : enter(e), update(u), exit(x) {}
  };

  typedef std::function<void(const std::string& from, const std::string& to)> ChangeHandler;
  typedef std::function<void(const std::string& name)> UnknownHandler;

  GaryMood& add(const std::string& name, const Hooks& hooks) {
    _moods[fold(name)] = hooks;
    return *this;
  }

  bool has(const std::string& name) const { return _moods.count(fold(name)) > 0; }
  const std::string& current() const { return _current; }
  bool is(const std::string& name) const { return fold(name) == _current; }

  // Switch moods. Runs exit on the old one, then enter on the new one. Setting the mood you
  // are already in does nothing unless `force` is true. Returns false for an unknown name.
  bool set(const std::string& name, bool force = false) {
    std::string key = fold(name);
    std::map<std::string, Hooks>::iterator it = _moods.find(key);
    if (it == _moods.end()) {
      if (_unknown) _unknown(name);
      return false;
    }
    if (key == _current && !force) return true;

    std::string from = _current;
    if (!from.empty()) {
      std::map<std::string, Hooks>::iterator old = _moods.find(from);
      if (old != _moods.end() && old->second.exit) old->second.exit();
    }
    _current = key;
    if (it->second.enter) it->second.enter();
    if (_onChange) _onChange(from, key);
    return true;
  }

  // Run the current mood's update hook. Call every loop().
  void loop() {
    if (_current.empty()) return;
    std::map<std::string, Hooks>::iterator it = _moods.find(_current);
    if (it != _moods.end() && it->second.update) it->second.update();
  }

  void onChange(const ChangeHandler& cb) { _onChange = cb; }
  void setUnknownHandler(const UnknownHandler& cb) { _unknown = cb; }

  // Messages of `type` set the mood to their command: "KAREN|talking" -> set("talking").
  void bind(GaryRouter& router, const char* type) {
    router.on(type, [this](const GaryMessage& m, const GaryMac&) { set(m.command); });
  }

 private:
  static std::string fold(const std::string& s) {
    std::string o = s;
    for (size_t i = 0; i < o.size(); i++)
      if (o[i] >= 'A' && o[i] <= 'Z') o[i] = (char)(o[i] - 'A' + 'a');
    return o;
  }

  std::map<std::string, Hooks> _moods;
  std::string _current;
  ChangeHandler _onChange;
  UnknownHandler _unknown;
};

#endif  // GARY_MOOD_H
