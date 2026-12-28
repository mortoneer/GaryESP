#ifndef GARY_JELLYFISH_H
#define GARY_JELLYFISH_H

// GaryJellyfish: Jellyfish Fields. LED segments and effects on top of FastLED.
// OPTIONAL: include this header explicitly (it is not part of Gary.h) and add FastLED to
// lib_deps. Generalized from karen-leds, karen-computer, on-air-sign and dmx-receiver.
//
//   CRGB leds[104];
//   GaryJellyfish fish(leds, 104);
//   GarySegment quiet;  quiet.add(1, 20);                     // 1-based, inclusive ranges
//   GarySegment talkA;  talkA.add(29, 50).add(63, 72).add(97, 104);
//   GarySegment talkB;  talkB.add(60, 63).add(73, 96);
//   GaryChase   quietFx(quiet, CRGB::Green, CRGB::White, 100);
//   GaryAlternate talkFx(talkA, talkB, CRGB::Green, 250);
//
//   setup(): FastLED.addLeds<WS2812B, 5, GRB>(leds, 104);   // pin must be compile-time, so you do this
//            fish.begin(50, 500);                            // brightness 50, 500 mA budget at 5 V
//            fish.setEffect(&quietFx);
//   loop():  fish.update();                                  // only calls FastLED.show() when pixels changed
//
// With GaryMood:  fish.bindMood(mood, "quiet", &quietFx);  fish.bindMood(mood, "talking", &talkFx);

#include <Arduino.h>
#include <FastLED.h>
#include <vector>
#include "GaryMood.h"
#include "GaryTimers.h"

// A set of LEDs addressed by 1-based position, as the strips are labelled when you wire them.
class GarySegment {
 public:
  GarySegment& add(uint16_t first, uint16_t last) {
    for (uint16_t i = first; i <= last; i++) _idx.push_back((uint16_t)(i - 1));
    return *this;
  }
  GarySegment& addOne(uint16_t position) { return add(position, position); }

  size_t size() const { return _idx.size(); }
  uint16_t pixel(size_t i) const { return _idx[i]; }  // 0-based pixel index

  void fill(CRGB* leds, uint16_t numLeds, const CRGB& color) const {
    for (size_t i = 0; i < _idx.size(); i++)
      if (_idx[i] < numLeds) leds[_idx[i]] = color;
  }

 private:
  std::vector<uint16_t> _idx;
};

// One animation. update() returns true if pixels changed and need to be shown.
class GaryEffect {
 public:
  virtual ~GaryEffect() {}
  virtual void begin(CRGB* leds, uint16_t n) = 0;
  virtual bool update(CRGB* leds, uint16_t n) = 0;
};

class GarySolid : public GaryEffect {
 public:
  explicit GarySolid(CRGB color) : _color(color) {}
  void setColor(CRGB c) { _color = c; _dirty = true; }
  void begin(CRGB* leds, uint16_t n) override {
    fill_solid(leds, n, _color);
    _dirty = false;
  }
  bool update(CRGB* leds, uint16_t n) override {
    if (!_dirty) return false;
    fill_solid(leds, n, _color);
    _dirty = false;
    return true;
  }

 private:
  CRGB _color;
  bool _dirty = false;
};

// Flip between two segments (karen "yelling" and "talking").
class GaryAlternate : public GaryEffect {
 public:
  GaryAlternate(const GarySegment& a, const GarySegment& b, CRGB color, unsigned long periodMs)
      : _a(a), _b(b), _color(color), _tick(periodMs), _first(true) {}
  void setColor(CRGB c) { _color = c; }      // takes effect on the next flip
  void begin(CRGB* leds, uint16_t n) override {
    fill_solid(leds, n, CRGB::Black);
    _first = true;
    _tick.reset();
  }
  bool update(CRGB* leds, uint16_t n) override {
    if (!_tick.ready()) return false;
    fill_solid(leds, n, CRGB::Black);
    (_first ? _a : _b).fill(leds, n, _color);
    _first = !_first;
    return true;
  }

 private:
  GarySegment _a, _b;
  CRGB _color;
  GaryEvery _tick;
  bool _first;
};

// A dot running along a segment over a solid base color (karen "quiet").
class GaryChase : public GaryEffect {
 public:
  GaryChase(const GarySegment& seg, CRGB base, CRGB dot, unsigned long periodMs)
      : _seg(seg), _base(base), _dot(dot), _tick(periodMs), _pos(0) {}
  void setColors(CRGB base, CRGB dot) { _base = base; _dot = dot; }  // applied on the next begin()
  void begin(CRGB* leds, uint16_t n) override {
    fill_solid(leds, n, CRGB::Black);
    _seg.fill(leds, n, _base);
    _pos = 0;
    _tick.reset();
  }
  bool update(CRGB* leds, uint16_t n) override {
    if (!_tick.ready() || _seg.size() == 0) return false;
    if (_seg.pixel(_pos) < n) leds[_seg.pixel(_pos)] = _base;
    _pos = (_pos + 1) % _seg.size();
    if (_seg.pixel(_pos) < n) leds[_seg.pixel(_pos)] = _dot;
    return true;
  }

 private:
  GarySegment _seg;
  CRGB _base, _dot;
  GaryEvery _tick;
  size_t _pos;
};

// Random sparks that fade out (karen "rainbow").
class GaryTwinkle : public GaryEffect {
 public:
  GaryTwinkle(unsigned long periodMs = 20, uint8_t fade = 10, uint8_t sparksPerTick = 5)
      : _tick(periodMs), _fade(fade), _sparks(sparksPerTick) {}
  void begin(CRGB* leds, uint16_t n) override {
    fill_solid(leds, n, CRGB::Black);
    _tick.reset();
  }
  bool update(CRGB* leds, uint16_t n) override {
    if (!_tick.ready()) return false;
    fadeToBlackBy(leds, n, _fade);
    for (uint8_t i = 0; i < _sparks; i++) leds[random16(n)] += CHSV(random8(), 200, 255);
    return true;
  }

 private:
  GaryEvery _tick;
  uint8_t _fade, _sparks;
};

// A rainbow that slides along the whole strip.
class GaryRainbowSweep : public GaryEffect {
 public:
  explicit GaryRainbowSweep(unsigned long periodMs = 20, uint8_t hueStep = 2, uint8_t spread = 10)
      : _tick(periodMs), _hue(0), _step(hueStep), _spread(spread) {}
  void begin(CRGB*, uint16_t) override { _tick.reset(); }
  bool update(CRGB* leds, uint16_t n) override {
    if (!_tick.ready()) return false;
    fill_rainbow(leds, n, _hue, _spread);
    _hue += _step;
    return true;
  }

 private:
  GaryEvery _tick;
  uint8_t _hue, _step, _spread;
};

// ---------------------------------------------------------------------------------------

class GaryJellyfish {
 public:
  GaryJellyfish(CRGB* leds, uint16_t count) : _leds(leds), _n(count), _fx(nullptr), _dirty(false) {}

  // Call after FastLED.addLeds<>(). milliamps > 0 enables FastLED's power limiter at 5 V.
  void begin(uint8_t brightness = 50, uint16_t milliamps = 0) {
    _defaultBrightness = brightness;
    FastLED.setBrightness(brightness);
    if (milliamps) FastLED.setMaxPowerInVoltsAndMilliamps(5, milliamps);
    clear();
  }

  // Switch effect. nullptr stops animating and leaves the pixels as they are.
  void setEffect(GaryEffect* fx) {
    _fx = fx;
    if (_fx) {
      _fx->begin(_leds, _n);
      _dirty = true;
    }
  }
  GaryEffect* effect() const { return _fx; }

  // Call every loop(). Calls FastLED.show() only if something changed.
  void update() {
    if (_fx && _fx->update(_leds, _n)) _dirty = true;
    if (_dirty) {
      FastLED.show();
      _dirty = false;
    }
  }

  void clear() {
    _fx = nullptr;
    fill_solid(_leds, _n, CRGB::Black);
    FastLED.show();
    _dirty = false;
  }

  void fill(CRGB color) {
    _fx = nullptr;
    fill_solid(_leds, _n, color);
    _dirty = true;
  }

  void setBrightness(uint8_t b) {
    FastLED.setBrightness(b);
    _dirty = true;
  }

  // Blocking rainbow, then fade to black. For boot-time "I'm alive" feedback only.
  void startupAnimation(unsigned long durationMs = 1500) {
    uint8_t saved = FastLED.getBrightness();
    FastLED.setBrightness(255);
    unsigned long start = millis();
    uint8_t hue = 0;
    while (millis() - start < durationMs) {
      fill_rainbow(_leds, _n, hue, (uint8_t)(255 / (_n ? _n : 1)));
      hue += 4;
      FastLED.show();
      delay(15);
    }
    for (int b = 255; b >= 0; b -= 15) {
      FastLED.setBrightness((uint8_t)b);
      FastLED.show();
      delay(10);
    }
    fill_solid(_leds, _n, CRGB::Black);
    FastLED.show();
    FastLED.setBrightness(saved);
    _fx = nullptr;
    _dirty = false;
  }

  // When the mood becomes `name`, switch to `fx`. With brightness >= 0 the mood also sets that
  // brightness on entry and restores the begin() brightness on exit, so each mood can have its own.
  void bindMood(GaryMood& mood, const char* name, GaryEffect* fx, int brightness = -1) {
    GaryMood::Hook enter = [this, fx, brightness]() {
      if (brightness >= 0) FastLED.setBrightness((uint8_t)brightness);
      setEffect(fx);
    };
    GaryMood::Hook leave;
    if (brightness >= 0) leave = [this]() { FastLED.setBrightness(_defaultBrightness); };
    mood.add(name, GaryMood::Hooks(enter, nullptr, leave));
  }

 private:
  CRGB* _leds;
  uint16_t _n;
  GaryEffect* _fx;
  bool _dirty;
  uint8_t _defaultBrightness = 50;
};

#endif  // GARY_JELLYFISH_H
