#ifndef GARY_MESSAGE_H
#define GARY_MESSAGE_H

// GaryMessage: the meow. The wire format shared by every project in the playground:
//
//     TYPE|COMMAND|DATA
//
//   "BUBBLES|START_BLOWING"          type=BUBBLES  command=START_BLOWING  data=""
//   "ON_AIR_SIGN|R|120"              type=ON_AIR_SIGN command=R           data=120
//   "AUDIO|TRIGGER|squid-left.wav"   type=AUDIO    command=TRIGGER        data=squid-left.wav
//   "DMX|145|200"                    type=DMX      command=145            data=200
//
// COMMAND and DATA are optional. DATA may itself contain '|' (everything after the second
// delimiter is data). Pure C++, no hardware needed.

#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string>

struct GaryMessage {
  static const size_t kMaxPayload = 250;  // ESP-NOW limit

  std::string type;
  std::string command;
  std::string data;

  GaryMessage() {}
  GaryMessage(const std::string& t, const std::string& c = "", const std::string& d = "")
      : type(t), command(c), data(d) {}

  static GaryMessage parse(const std::string& raw) {
    GaryMessage m;
    size_t first = raw.find('|');
    if (first == std::string::npos) {
      m.type = raw;
      return m;
    }
    m.type = raw.substr(0, first);
    size_t second = raw.find('|', first + 1);
    if (second == std::string::npos) {
      m.command = raw.substr(first + 1);
    } else {
      m.command = raw.substr(first + 1, second - first - 1);
      m.data = raw.substr(second + 1);
    }
    return m;
  }

  static GaryMessage parse(const uint8_t* bytes, size_t len) {
    return parse(std::string(reinterpret_cast<const char*>(bytes), len));
  }

  // Back to wire form. Trailing empty fields are dropped, but an empty command is kept
  // when data is present so that fields stay in position ("T||data").
  std::string toString() const {
    std::string s = type;
    if (!command.empty() || !data.empty()) {
      s += '|';
      s += command;
    }
    if (!data.empty()) {
      s += '|';
      s += data;
    }
    return s;
  }

  // Always three fields: "TYPE|COMMAND|DATA", even when the last ones are empty
  // ("AUDIO|TRIGGER|"). For hosts that match on the trailing delimiter.
  std::string toStringFull() const { return type + "|" + command + "|" + data; }

  bool fits() const { return toString().size() <= kMaxPayload; }

  // Type and command compare case-insensitively, the same as GaryRouter.
  bool is(const char* t) const { return equalsIgnoreCase(type, t); }
  bool is(const char* t, const char* c) const { return equalsIgnoreCase(type, t) && equalsIgnoreCase(command, c); }

  static bool equalsIgnoreCase(const std::string& a, const std::string& b) {
    if (a.size() != b.size()) return false;
    for (size_t i = 0; i < a.size(); i++) {
      char x = a[i], y = b[i];
      if (x >= 'A' && x <= 'Z') x = (char)(x - 'A' + 'a');
      if (y >= 'A' && y <= 'Z') y = (char)(y - 'A' + 'a');
      if (x != y) return false;
    }
    return true;
  }

  // Numeric helpers. Return fallback if the field is empty or not a number.
  long commandInt(long fallback = 0) const { return toInt(command, fallback); }
  long dataInt(long fallback = 0) const { return toInt(data, fallback); }

 private:
  static long toInt(const std::string& s, long fallback) {
    if (s.empty()) return fallback;
    char* end = nullptr;
    long v = strtol(s.c_str(), &end, 10);
    return (end && *end == '\0') ? v : fallback;
  }
};

#endif  // GARY_MESSAGE_H
