#ifndef GARY_DMX_H
#define GARY_DMX_H

// GaryDmx: map DMX channels to actions. Generalized from scoreboard-leds' DmxReader,
// dmx-receiver's watch list, and dmx-sniffer's forwarding rules. Pure C++, no DMX driver needed;
// feed it values from esp_dmx, from the "DMX|channel|value" ESP-NOW messages, or from tests.
//
//   GaryDmxMap dmx;
//   dmx.trigger(151, [](int v) { nextScene(); });             // fires on change when value > 0
//   dmx.level(146, [](int v) { red = v; });                   // fires on every change
//   dmx.range(145, 156, [](int ch, int v) { ... });           // fires for any channel in range
//
//   dmx.update(146, 200);                                     // one channel
//   dmx.ingest(frame, size);                                  // whole frame (index = channel)
//   GaryDmxMap::bind(dmx, comm.router());                     // consume "DMX|ch|val" messages
//
// Rate limiting for ingest(): setMinInterval(100) processes at most one frame per 100 ms.
// Frames skipped for rate are not lost: changes are compared against the last *processed*
// frame, so they fire on the next one.

#include <functional>
#include <map>
#include <stddef.h>
#include <stdio.h>
#include <string>
#include <stdint.h>
#include <vector>
#include "GaryMessage.h"
#include "GaryRouter.h"
#include "GaryTimers.h"

class GaryDmxMap {
 public:
  static const int kMaxChannels = 512;

  typedef std::function<void(int value)> ValueHandler;
  typedef std::function<void(int channel, int value)> ChannelHandler;

  GaryDmxMap() : _frame(kMaxChannels + 1, 0), _known(kMaxChannels + 1, false), _lastFrame(0), _throttleArmed(true), _minInterval(0) {}

  // Fires when the channel changes to a value above zero (buttons, scene steppers).
  GaryDmxMap& trigger(int channel, const ValueHandler& cb) { _bindings[channel] = Binding(cb, false); return *this; }

  // Fires on every change, including to zero (sliders, colors).
  GaryDmxMap& level(int channel, const ValueHandler& cb) { _bindings[channel] = Binding(cb, true); return *this; }

  // Fires on every change of any channel in [first, last]. Runs in addition to trigger/level.
  GaryDmxMap& range(int first, int last, const ChannelHandler& cb) {
    Range r;
    r.first = first;
    r.last = last;
    r.cb = cb;
    _ranges.push_back(r);
    return *this;
  }

  // Latest value seen for a channel (0 if never set).
  int value(int channel) const { return inRange(channel) ? _frame[channel] : 0; }

  void setMinInterval(unsigned long ms) { _minInterval = ms; }

  // Record a value without calling any handler. Use it to start in sync with a source you
  // do not want to replay (for example, a DMX console that is already at some levels).
  void seed(int channel, int value) {
    if (!inRange(channel)) return;
    _frame[channel] = (uint8_t)(value < 0 ? 0 : value > 255 ? 255 : value);
    _known[channel] = true;
  }
  void seedFrame(const uint8_t* frame, size_t size) {
    size_t top = size < (size_t)(kMaxChannels + 1) ? size : (size_t)(kMaxChannels + 1);
    for (size_t ch = 1; ch < top; ch++) seed((int)ch, frame[ch]);
  }

  // The first frame passed to ingest() only seeds the map; handlers fire from the second frame on.
  // Off by default, which keeps the 1.0 behavior (every channel counts as changed on the first frame).
  void setSilentFirstFrame(bool on) { _silentFirst = on; }

  // Set one channel. Returns true if the value changed.
  bool update(int channel, int value) {
    if (!inRange(channel)) return false;
    if (value < 0) value = 0;
    if (value > 255) value = 255;
    bool changed = !_known[channel] || _frame[channel] != value;
    _frame[channel] = (uint8_t)value;
    _known[channel] = true;
    if (!changed) return false;

    std::map<int, Binding>::iterator it = _bindings.find(channel);
    if (it != _bindings.end() && it->second.cb && (it->second.level || value > 0)) it->second.cb(value);
    for (size_t i = 0; i < _ranges.size(); i++) {
      if (channel >= _ranges[i].first && channel <= _ranges[i].last && _ranges[i].cb) _ranges[i].cb(channel, value);
    }
    return true;
  }

  // Process a whole DMX frame where frame[channel] is the value of that channel
  // (frame[0] is the start code, as returned by esp_dmx). Returns the number of changes,
  // or -1 if the frame was skipped for rate limiting.
  int ingest(const uint8_t* frame, size_t size) {
    if (_minInterval) {
      unsigned long now = millis();
      if (!_throttleArmed && now - _lastFrame < _minInterval) return -1;
      _throttleArmed = false;
      _lastFrame = now;
    }
    if (_silentFirst && !_firstDone) {
      _firstDone = true;
      seedFrame(frame, size);
      return 0;
    }
    int changes = 0;
    size_t top = size < (size_t)(kMaxChannels + 1) ? size : (size_t)(kMaxChannels + 1);
    for (size_t ch = 1; ch < top; ch++) {
      if (update((int)ch, frame[ch])) changes++;
    }
    return changes;
  }

  // ---- Wire format: DMX|channel|value -----------------------------------------------------

  static GaryMessage toMessage(int channel, int value) {
    return GaryMessage("DMX", itoa10(channel), itoa10(value));
  }

  static bool fromMessage(const GaryMessage& m, int& channel, int& value) {
    if (!m.is("DMX") || m.command.empty() || m.data.empty()) return false;
    channel = (int)m.commandInt(-1);
    value = (int)m.dataInt(-1);
    return channel > 0 && value >= 0;
  }

  // Route incoming "DMX|channel|value" messages into the map.
  static void bind(GaryDmxMap& map, GaryRouter& router) {
    GaryDmxMap* self = &map;
    router.on("DMX", [self](const GaryMessage& m, const GaryMac&) {
      int ch, v;
      if (fromMessage(m, ch, v)) self->update(ch, v);
    });
  }

 private:
  struct Binding {
    ValueHandler cb;
    bool level;
    Binding() : level(false) {}
    Binding(const ValueHandler& c, bool l) : cb(c), level(l) {}
  };
  struct Range {
    int first, last;
    ChannelHandler cb;
  };

  static std::string itoa10(int v) {
    char buf[12];
    snprintf(buf, sizeof(buf), "%d", v);
    return std::string(buf);
  }

  static bool inRange(int ch) { return ch >= 1 && ch <= kMaxChannels; }

  std::vector<uint8_t> _frame;
  std::vector<bool> _known;
  std::map<int, Binding> _bindings;
  std::vector<Range> _ranges;
  unsigned long _lastFrame;
  bool _throttleArmed;
  unsigned long _minInterval;
  bool _silentFirst = false;
  bool _firstDone = false;
};

#endif  // GARY_DMX_H
