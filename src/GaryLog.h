#ifndef GARY_LOG_H
#define GARY_LOG_H

// GaryLog: Squidward's complaint department. Tagged, leveled logging.
//
//   GARY_LOGI("OnAirSign", "brightness %d", value);   ->  [OnAirSign] brightness 153
//   GARY_LOGW / GARY_LOGE / GARY_LOGD
//
// Route logs somewhere else (for example to a peer) with GaryLog::setSink().

#include <Arduino.h>
#include <stdarg.h>
#include <stdio.h>
#include <functional>

enum class GaryLevel : uint8_t { Debug = 0, Info = 1, Warn = 2, Error = 3, Off = 4 };

class GaryLog {
 public:
  typedef std::function<void(GaryLevel level, const char* tag, const char* message)> Sink;

  static void setLevel(GaryLevel level) { state().level = level; }
  static GaryLevel level() { return state().level; }

  // Replace the default Serial output. Pass nullptr to restore it.
  static void setSink(Sink sink) { state().sink = sink; }

  // Also send every line to this sink, in addition to Serial (e.g. a LOG| message to a peer).
  static void setMirror(Sink sink) { state().mirror = sink; }

  static void log(GaryLevel level, const char* tag, const char* fmt, ...) {
    State& s = state();
    if (level < s.level || level == GaryLevel::Off) return;
    char buf[192];
    va_list args;
    va_start(args, fmt);
    vsnprintf(buf, sizeof(buf), fmt, args);
    va_end(args);
    if (s.sink) {
      s.sink(level, tag, buf);
    } else {
      Serial.print('[');
      Serial.print(tag);
      Serial.print("] ");
      if (level == GaryLevel::Warn) Serial.print("WARN: ");
      if (level == GaryLevel::Error) Serial.print("ERROR: ");
      Serial.println(buf);
    }
    if (s.mirror) s.mirror(level, tag, buf);
  }

 private:
  struct State {
    GaryLevel level;
    Sink sink;
    Sink mirror;
    State() : level(GaryLevel::Info) {}
  };
  static State& state() {
    static State s;
    return s;
  }
};

#define GARY_LOGD(tag, ...) GaryLog::log(GaryLevel::Debug, tag, __VA_ARGS__)
#define GARY_LOGI(tag, ...) GaryLog::log(GaryLevel::Info, tag, __VA_ARGS__)
#define GARY_LOGW(tag, ...) GaryLog::log(GaryLevel::Warn, tag, __VA_ARGS__)
#define GARY_LOGE(tag, ...) GaryLog::log(GaryLevel::Error, tag, __VA_ARGS__)

#endif  // GARY_LOG_H
