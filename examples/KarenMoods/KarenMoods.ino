// karen-leds, rebuilt on Gary. An LED sign with moods that other devices set by message:
//   KAREN|quiet   KAREN|talking   KAREN|yelling   KAREN|rainbow   KAREN|off
// Needs FastLED.
//
// The 1-based LED addresses are the ones from the original karen-leds.cpp, written as ranges
// instead of a hundred numbers.

#include <Gary.h>
#include <GaryJellyfish.h>

#define NUM_LEDS 104
#define LED_DATA_PIN 5

CRGB leds[NUM_LEDS];
GaryJellyfish fish(leds, NUM_LEDS);
GaryComm comm;
GaryMood mood;

GarySegment quietSeg, yellA, yellB, talkA, talkB;
GaryChase quietFx(quietSeg, CRGB::Green, CRGB::White, 100);
GaryAlternate yellFx(yellB, yellA, CRGB::Red, 150);    // the original flashes pattern "two" first
GaryAlternate talkFx(talkB, talkA, CRGB::Green, 250);
GaryTwinkle rainbowFx(20, 10, 5);

void setup() {
  GaryShell::begin("KarenMoods");

  quietSeg.add(1, 20);
  yellA.add(21, 63);
  yellB.add(73, 96);
  talkA.add(29, 50).add(63, 72).add(97, 104);
  talkB.add(60, 63).add(73, 96);

  FastLED.addLeds<WS2812B, LED_DATA_PIN, GRB>(leds, NUM_LEDS);
  fish.begin(50, 500);   // brightness 50, 500 mA budget

  fish.bindMood(mood, "quiet", &quietFx);
  fish.bindMood(mood, "talking", &talkFx);
  fish.bindMood(mood, "yelling", &yellFx, 90);   // yelling is brighter; other moods restore 50
  fish.bindMood(mood, "rainbow", &rainbowFx);
  mood.add("off", GaryMood::Hooks([]() { fish.clear(); }));
  mood.onChange([](const std::string& from, const std::string& to) {
    GARY_LOGI("Karen", "%s -> %s", from.c_str(), to.c_str());
  });
  mood.setUnknownHandler([](const std::string& name) { GARY_LOGW("Karen", "unknown mood '%s'", name.c_str()); });

  comm.begin("KarenLEDs", "LED Controller");
  comm.addPeer("remote", "aa:bb:cc:00:00:04", "karen remote");
  mood.bind(comm.router(), "KAREN");   // "KAREN|yelling" -> mood.set("yelling")

  mood.set("quiet");
}

void loop() {
  comm.loop();
  mood.loop();
  fish.update();   // FastLED.show() only when pixels changed
}
