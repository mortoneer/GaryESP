// on-air-sign, rebuilt on Gary. Needs FastLED (lib_deps = fastled/FastLED).
//
// Messages: ON_AIR_SIGN|ON, |OFF, |ON_WITH_RAINBOW, |BRIGHTNESS_UP, |BRIGHTNESS_DOWN,
//           |BRIGHTNESS|<0-255>, |R|<0-255>, |G|..., |B|...
// The dmx-sniffer sends the same messages for its channels 157-160.
//
// Compare with on-air-sign.cpp: no strcmp chains, no sscanf, no Preferences keys by hand,
// and settings only hit flash when they change.

#include <Gary.h>
#include <GaryJellyfish.h>

#define NUM_LEDS 10
#define LED_DATA_PIN 5

CRGB leds[NUM_LEDS];
GaryJellyfish fish(leds, NUM_LEDS);
GaryComm comm;
GaryPineapple home("on-air-sign");
GaryValue<uint8_t> brightness(home, "brightness", 153);
GaryValue<uint8_t> red(home, "r", 0), green(home, "g", 0), blue(home, "b", 0);
GaryRainbowSweep rainbow(5, 6, 25);
GaryOneShot rainbowDone;

void showColor() {
  fish.fill(CRGB(red, green, blue));
}

void stepBrightness(int delta) {
  int b = constrain((int)brightness + delta, 0, 255);
  brightness = (uint8_t)b;
  fish.setBrightness(brightness);
  GARY_LOGI("OnAirSign", "brightness %d", b);
}

void setup() {
  GaryShell::begin("OnAirSign");
  home.begin();

  FastLED.addLeds<WS2812B, LED_DATA_PIN, GRB>(leds, NUM_LEDS).setCorrection(TypicalLEDStrip);
  fish.begin(brightness);
  fish.clear();

  comm.begin("OnAirSign", "On Air Sign");
  GaryRouter& r = comm.router();

  r.on("ON_AIR_SIGN", "ON", [](const GaryMessage&, const GaryMac&) { fish.fill(CRGB::White); });
  r.on("ON_AIR_SIGN", "OFF", [](const GaryMessage&, const GaryMac&) { fish.clear(); });
  r.on("ON_AIR_SIGN", "ON_WITH_RAINBOW", [](const GaryMessage&, const GaryMac&) {
    fish.setEffect(&rainbow);
    rainbowDone.start(300);   // non-blocking, unlike the old 300 ms delay() loop
  });
  r.on("ON_AIR_SIGN", "BRIGHTNESS_UP", [](const GaryMessage&, const GaryMac&) { stepBrightness(+5); });
  r.on("ON_AIR_SIGN", "BRIGHTNESS_DOWN", [](const GaryMessage&, const GaryMac&) { stepBrightness(-5); });
  r.on("ON_AIR_SIGN", "BRIGHTNESS", [](const GaryMessage& m, const GaryMac&) {
    brightness = (uint8_t)constrain(m.dataInt(), 0, 255);
    fish.setBrightness(brightness);
  });
  r.on("ON_AIR_SIGN", "R", [](const GaryMessage& m, const GaryMac&) { red = (uint8_t)constrain(m.dataInt(), 0, 255); showColor(); });
  r.on("ON_AIR_SIGN", "G", [](const GaryMessage& m, const GaryMac&) { green = (uint8_t)constrain(m.dataInt(), 0, 255); showColor(); });
  r.on("ON_AIR_SIGN", "B", [](const GaryMessage& m, const GaryMac&) { blue = (uint8_t)constrain(m.dataInt(), 0, 255); showColor(); });

  // The old firmware also accepted DMX|ON_AIR_SIGN_ON / _OFF. Keep that.
  r.on("DMX", "ON_AIR_SIGN_ON", [](const GaryMessage&, const GaryMac&) { fish.fill(CRGB::White); });
  r.on("DMX", "ON_AIR_SIGN_OFF", [](const GaryMessage&, const GaryMac&) { fish.clear(); });
}

void loop() {
  comm.loop();
  if (rainbowDone.expired()) fish.fill(CRGB::White);
  fish.update();
}
