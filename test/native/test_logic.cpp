#include <Arduino.h>
#include "GaryBlink.h"
#include "GaryButton.h"
#include "GaryConsole.h"
#include "GaryDmx.h"
#include "GaryFootstep.h"
#include "GaryMood.h"
#include "GaryTimers.h"
#include "test.h"

// ---- Timers ----------------------------------------------------------------------------

TEST(throttle_first_call_passes_then_blocks_until_delay) {
  stubSetTime(10);
  GaryThrottle t(100);
  CHECK(t.trigger());
  CHECK(!t.trigger());
  stubAdvance(99);
  CHECK(!t.trigger());
  stubAdvance(1);
  CHECK(t.trigger());
  t.reset();
  CHECK(t.trigger());
  stubSetTime(100000);
}

TEST(every_fires_once_per_interval) {
  GaryEvery e(50);
  CHECK(!e.ready());
  stubAdvance(50);
  CHECK(e.ready());
  CHECK(!e.ready());
  stubAdvance(50);
  CHECK(e.ready());
}

TEST(debounce_leading_edge_with_cooldown) {
  GaryDebounce d(50);
  int detected = 0, cleared = 0;
  d.onDetected([&]() { detected++; });
  d.onCleared([&]() { cleared++; });
  CHECK(d.update(true));  // fires immediately
  CHECK(!d.update(true));
  CHECK_EQ(detected, 1);
  d.update(false);
  CHECK_EQ(cleared, 1);
  CHECK(!d.update(true));  // still cooling down: bounce ignored
  stubAdvance(50);
  d.update(false);          // cooldown over, back to idle
  CHECK(d.update(true));
  CHECK_EQ(detected, 2);
}

TEST(settle_needs_stable_input) {
  GarySettle s(30);
  CHECK(!s.update(true));
  stubAdvance(20);
  CHECK(!s.update(false));  // bounce resets
  CHECK(!s.update(true));
  stubAdvance(29);
  CHECK(!s.update(true));
  stubAdvance(1);
  CHECK(s.update(true));
  CHECK(!s.update(true));  // only once per press
}

TEST(oneshot_fires_once) {
  GaryOneShot o;
  CHECK(!o.expired());
  o.start(50);
  CHECK(!o.expired());
  stubAdvance(50);
  CHECK(o.expired());
  CHECK(!o.expired());
}

TEST(timers_survive_millis_rollover) {
  stubSetTime(0xFFFFFFF0UL);
  GaryEvery e(100);
  stubAdvance(0x20);  // wraps past zero
  CHECK(!e.ready());
  stubAdvance(100);
  CHECK(e.ready());
  GaryOneShot o;
  stubSetTime(0xFFFFFFF0UL);
  o.start(0x40);
  stubAdvance(0x20);
  CHECK(!o.expired());
  stubAdvance(0x20);
  CHECK(o.expired());
  stubSetTime(100000);
}

// ---- Blink -----------------------------------------------------------------------------

TEST(blink_respects_active_low) {
  GaryBlink led(8, true);
  led.begin();
  CHECK_EQ(digitalRead(8), HIGH);  // off = HIGH for active-low
  led.on();
  CHECK_EQ(digitalRead(8), LOW);
}

TEST(blink_counts_blinks_without_blocking) {
  GaryBlink led(2, false);
  led.begin();
  led.blink(2, 100, 100);
  CHECK(led.isOn());
  int rising = 1;
  bool prev = true;
  for (int i = 0; i < 100; i++) {
    stubAdvance(10);
    led.loop();
    if (led.isOn() && !prev) rising++;
    prev = led.isOn();
  }
  CHECK_EQ(rising, 2);
  CHECK(!led.isOn());
  CHECK(!led.busy());
}

TEST(blink_pulse_turns_off_after_duration) {
  GaryBlink led(2, false);
  led.begin();
  led.pulse(50);
  CHECK(led.isOn());
  stubAdvance(49);
  led.loop();
  CHECK(led.isOn());
  stubAdvance(1);
  led.loop();
  CHECK(!led.isOn());
}

// ---- Button ----------------------------------------------------------------------------

TEST(button_press_release_and_long_press) {
  GaryButton b(12, 20);
  int press = 0, release = 0, held = 0;
  b.onPress([&]() { press++; });
  b.onRelease([&]() { release++; });
  b.onLongPress(500, [&]() { held++; });
  b.feed(true);
  CHECK_EQ(press, 1);
  CHECK(b.isDown());
  stubAdvance(400);
  b.feed(true);
  CHECK_EQ(held, 0);
  stubAdvance(100);
  b.feed(true);
  CHECK_EQ(held, 1);
  stubAdvance(100);
  b.feed(true);
  CHECK_EQ(held, 1);  // once per hold
  b.feed(false);
  CHECK_EQ(release, 1);
  CHECK(!b.isDown());
}

TEST(buttonbank_layers_switch_meaning) {
  GaryButtonBank bank;
  std::string log;
  bank.bind(21, 1, [&]() { log += "karen-rainbow;"; });
  bank.bind(21, 2, [&]() { log += "avalanche;"; });
  bank.bind(26, 1, [&]() { log += "u1-only;"; });
  bank.bindLayerSwitch(12, 1);
  bank.bindLayerSwitch(13, 2);

  bank.feed(21, true);
  bank.feed(21, false);
  stubAdvance(100);
  bank.feed(21, false);
  CHECK_EQ(log, std::string("karen-rainbow;"));

  bank.feed(13, true);  // switch to layer 2
  CHECK_EQ(bank.layer(), 2);
  bank.feed(21, true);
  CHECK_EQ(log, std::string("karen-rainbow;avalanche;"));

  bank.feed(26, true);  // bound only on layer 1: nothing happens on layer 2
  CHECK_EQ(log, std::string("karen-rainbow;avalanche;"));
}

TEST(buttonbank_any_layer_and_any_press_hook) {
  GaryButtonBank bank;
  int hits = 0, any = 0;
  bank.bind(5, [&]() { hits++; });
  bank.onAnyPress([&](uint8_t pin, uint8_t layer) { any += pin + layer; });
  bank.setLayer(3);
  bank.feed(5, true);
  CHECK_EQ(hits, 1);
  CHECK_EQ(any, 5 + 3);
}

// ---- Footstep --------------------------------------------------------------------------

static void calibrate(GaryFootstep& f, int level, int samples) {
  for (int i = 0; i < samples; i++) f.update(level);
}

TEST(footstep_learns_baseline_then_detects_a_step) {
  GaryFootstep::Config cfg;
  cfg.calibrationSamples = 20;
  cfg.minStepIntervalMs = 100;
  GaryFootstep f("L", cfg);
  CHECK(f.state() == GaryFootstep::ADAPTING);
  calibrate(f, 2000, 20);
  CHECK(f.state() == GaryFootstep::PLANTED);
  CHECK_EQ(f.baseline(), 2000);

  CHECK(!f.update(2000));
  CHECK(!f.update(1000));  // lifted (below 75% of 2000)
  CHECK(f.state() == GaryFootstep::LIFTED);
  stubAdvance(200);
  CHECK(f.update(2600));   // lands (above 115%)
  CHECK(!f.update(2600));  // one step, not many
  CHECK(f.state() == GaryFootstep::PLANTED);
}

TEST(footstep_ignores_steps_closer_than_min_interval) {
  GaryFootstep::Config cfg;
  cfg.calibrationSamples = 10;
  cfg.minStepIntervalMs = 300;
  GaryFootstep f("L", cfg);
  calibrate(f, 2000, 10);
  stubAdvance(1000);
  f.update(500);
  CHECK(f.update(2700));
  f.update(2000);
  f.update(500);
  stubAdvance(100);
  CHECK(!f.update(2700));  // too soon
  stubAdvance(300);
  CHECK(f.update(2700));
}

TEST(footstep_small_wobble_is_not_a_step) {
  GaryFootstep::Config cfg;
  cfg.calibrationSamples = 10;
  GaryFootstep f("L", cfg);
  calibrate(f, 2000, 10);
  stubAdvance(1000);
  for (int i = 0; i < 200; i++) {
    CHECK(!f.update(2000 + ((i % 2) ? 60 : -60)));
  }
}

TEST(footstep_baseline_follows_slow_drift) {
  GaryFootstep::Config cfg;
  cfg.calibrationSamples = 10;
  cfg.decay = 0.9f;
  GaryFootstep f("L", cfg);
  calibrate(f, 2000, 10);
  for (int i = 0; i < 300; i++) f.update(2200);
  CHECK(f.baseline() > 2150);
}

TEST(footstep_reset_relearns) {
  GaryFootstep::Config cfg;
  cfg.calibrationSamples = 5;
  GaryFootstep f("L", cfg);
  calibrate(f, 2000, 5);
  f.reset();
  CHECK(f.state() == GaryFootstep::ADAPTING);
  calibrate(f, 1000, 5);
  CHECK_EQ(f.baseline(), 1000);
}

TEST(footstep_planted_threshold_is_clamped_below_adc_max) {
  GaryFootstep::Config cfg;
  cfg.calibrationSamples = 5;
  GaryFootstep f("L", cfg);
  calibrate(f, 4095, 5);
  f.update(4095);
  CHECK(f.plantedThreshold() <= 4090);
}

// ---- Mood ------------------------------------------------------------------------------

TEST(mood_runs_exit_then_enter_and_updates_current) {
  GaryMood mood;
  std::string log;
  mood.add("quiet", GaryMood::Hooks([&]() { log += "+q "; }, [&]() { log += "uq "; }, [&]() { log += "-q "; }));
  mood.add("yelling", GaryMood::Hooks([&]() { log += "+y "; }, [&]() { log += "uy "; }));
  CHECK(mood.set("quiet"));
  mood.loop();
  CHECK(mood.set("YELLING"));  // case-insensitive
  mood.loop();
  CHECK_EQ(log, std::string("+q uq -q +y uy "));
  CHECK_EQ(mood.current(), std::string("yelling"));
}

TEST(mood_same_state_is_a_no_op_unless_forced) {
  GaryMood mood;
  int enters = 0;
  mood.add("a", GaryMood::Hooks([&]() { enters++; }));
  mood.set("a");
  mood.set("a");
  CHECK_EQ(enters, 1);
  mood.set("a", true);
  CHECK_EQ(enters, 2);
}

TEST(mood_unknown_name_is_reported_and_state_kept) {
  GaryMood mood;
  mood.add("a", GaryMood::Hooks());
  mood.set("a");
  std::string unknown;
  mood.setUnknownHandler([&](const std::string& n) { unknown = n; });
  CHECK(!mood.set("zzz"));
  CHECK_EQ(unknown, std::string("zzz"));
  CHECK_EQ(mood.current(), std::string("a"));
}

TEST(mood_change_callback_and_router_binding) {
  GaryMood mood;
  std::string changes;
  mood.add("quiet", GaryMood::Hooks());
  mood.add("rainbow", GaryMood::Hooks());
  mood.onChange([&](const std::string& from, const std::string& to) { changes += from + ">" + to + ";"; });
  GaryRouter router;
  mood.bind(router, "KAREN");
  router.dispatch(GaryMessage::parse("KAREN|quiet"), GaryMac());
  router.dispatch(GaryMessage::parse("KAREN|Rainbow"), GaryMac());
  CHECK_EQ(changes, std::string(">quiet;quiet>rainbow;"));
}

// ---- DMX -------------------------------------------------------------------------------

TEST(dmx_trigger_fires_on_change_to_nonzero_only) {
  GaryDmxMap dmx;
  int fired = 0;
  dmx.trigger(151, [&](int) { fired++; });
  dmx.update(151, 0);
  CHECK_EQ(fired, 0);
  dmx.update(151, 255);
  CHECK_EQ(fired, 1);
  dmx.update(151, 255);  // no change
  CHECK_EQ(fired, 1);
  dmx.update(151, 0);    // falling edge does not fire
  CHECK_EQ(fired, 1);
  dmx.update(151, 10);
  CHECK_EQ(fired, 2);
}

TEST(dmx_level_fires_on_every_change_including_zero) {
  GaryDmxMap dmx;
  std::vector<int> seen;
  dmx.level(146, [&](int v) { seen.push_back(v); });
  dmx.update(146, 100);
  dmx.update(146, 100);
  dmx.update(146, 0);
  CHECK_EQ(seen.size(), (size_t)2);
  CHECK_EQ(seen[1], 0);
}

TEST(dmx_first_zero_is_not_a_change_for_levels_but_is_known) {
  GaryDmxMap dmx;
  int n = 0;
  dmx.level(1, [&](int) { n++; });
  dmx.update(1, 0);  // first sighting counts as a change so a level starts in sync
  CHECK_EQ(n, 1);
  dmx.update(1, 0);
  CHECK_EQ(n, 1);
}

TEST(dmx_range_and_value_and_clamping) {
  GaryDmxMap dmx;
  std::vector<int> chans;
  dmx.range(145, 156, [&](int ch, int) { chans.push_back(ch); });
  dmx.update(144, 1);
  dmx.update(145, 1);
  dmx.update(156, 1);
  dmx.update(157, 1);
  CHECK_EQ(chans.size(), (size_t)2);
  dmx.update(10, 999);
  CHECK_EQ(dmx.value(10), 255);
  CHECK(!dmx.update(0, 5));
  CHECK(!dmx.update(513, 5));
}

TEST(dmx_ingest_frame_diffs_against_previous) {
  GaryDmxMap dmx;
  std::vector<int> chans;
  dmx.range(1, 512, [&](int ch, int) { chans.push_back(ch); });
  uint8_t frame[20] = {0};
  frame[5] = 10;
  frame[7] = 20;
  CHECK_EQ(dmx.ingest(frame, 20), 19);  // first frame: every channel is new
  chans.clear();
  frame[7] = 21;
  CHECK_EQ(dmx.ingest(frame, 20), 1);
  CHECK_EQ(chans[0], 7);
}

TEST(dmx_ingest_rate_limit_defers_changes_instead_of_losing_them) {
  GaryDmxMap dmx;
  dmx.setMinInterval(100);
  uint8_t frame[10] = {0};
  CHECK(dmx.ingest(frame, 10) >= 0);
  frame[3] = 50;
  stubAdvance(40);
  CHECK_EQ(dmx.ingest(frame, 10), -1);  // skipped
  CHECK_EQ(dmx.value(3), 0);
  stubAdvance(80);
  CHECK_EQ(dmx.ingest(frame, 10), 1);   // the change fires on the next processed frame
  CHECK_EQ(dmx.value(3), 50);
}

TEST(dmx_wire_format_and_router_binding) {
  GaryMessage m = GaryDmxMap::toMessage(146, 200);
  CHECK_EQ(m.toString(), std::string("DMX|146|200"));
  int ch = 0, v = 0;
  CHECK(GaryDmxMap::fromMessage(m, ch, v));
  CHECK_EQ(ch, 146);
  CHECK_EQ(v, 200);
  CHECK(!GaryDmxMap::fromMessage(GaryMessage::parse("DMX|x|1"), ch, v));
  CHECK(!GaryDmxMap::fromMessage(GaryMessage::parse("DMX|5"), ch, v));
  CHECK(!GaryDmxMap::fromMessage(GaryMessage::parse("KAREN|5|1"), ch, v));

  GaryDmxMap dmx;
  GaryRouter router;
  int red = -1;
  dmx.level(146, [&](int val) { red = val; });
  GaryDmxMap::bind(dmx, router);
  router.dispatch(GaryMessage::parse("DMX|146|77"), GaryMac());
  CHECK_EQ(red, 77);
}

// ---- Console ---------------------------------------------------------------------------

TEST(console_dispatches_commands_with_args) {
  GaryConsole c;
  std::string got;
  c.on("led", "led on|off", [&](const std::string& a) { got = a; });
  CHECK(c.handleLine("LED on\r\n"));
  CHECK_EQ(got, std::string("on"));
  CHECK(c.handleLine("led|off"));
  CHECK_EQ(got, std::string("off"));
}

TEST(console_relay_style_args_keep_inner_pipes) {
  GaryConsole c;
  std::string got;
  c.on("RELAY", "", [&](const std::string& a) { got = a; });
  c.handleLine("RELAY|aa:bb:cc:dd:ee:ff|KAREN|rainbow");
  CHECK_EQ(got, std::string("aa:bb:cc:dd:ee:ff|KAREN|rainbow"));
}

TEST(console_help_and_unknown) {
  GaryConsole c;
  std::vector<std::string> out;
  c.setPrinter([&](const std::string& s) { out.push_back(s); });
  c.on("recalibrate", "learn baseline", nullptr);
  CHECK(c.handleLine("help"));
  CHECK(out.size() >= 2);
  out.clear();
  CHECK(!c.handleLine("bogus"));
  CHECK_EQ(out.size(), (size_t)1);
  CHECK(!c.handleLine("   "));
}

TEST(console_feedchar_assembles_lines) {
  GaryConsole c;
  int n = 0;
  c.on("ping", "", [&](const std::string&) { n++; });
  const char* text = "pi";
  for (const char* p = text; *p; p++) c.feedChar(*p);
  CHECK_EQ(n, 0);
  c.feedChar('n');
  c.feedChar('g');
  c.feedChar('\r');
  c.feedChar('\n');
  CHECK_EQ(n, 1);
}

// ---- 1.1.0 additions ---------------------------------------------------------------------

TEST(buttonbank_active_high_reads_the_pin_high) {
  GaryButtonBank bank(false);
  int hits = 0;
  bank.bind(7, [&]() { hits++; });
  // feed() takes "pressed", independent of polarity; polarity is applied when reading the pin
  bank.feed(7, true);
  CHECK_EQ(hits, 1);
  digitalWrite(7, HIGH);   // wired active-high: HIGH means pressed
  bank.begin();
  stubAdvance(100);
  bank.feed(7, false);
  stubAdvance(100);
  bank.feed(7, false);
  bank.loop();             // loop() reads the pin through the stub: HIGH = pressed for active-high
  CHECK_EQ(hits, 2);
  digitalWrite(7, LOW);
}

TEST(buttonbank_bind_none_blocks_fallback_but_still_logs) {
  GaryButtonBank bank;
  int any = 0, anyAction = 0, logged = 0;
  bank.bind(26, [&]() { anyAction++; });   // layer 0 = any
  bank.bindNone(26, 2);                    // but nothing on layer 2
  bank.onAnyPress([&](uint8_t, uint8_t) { logged++; });
  bank.setLayer(1);
  bank.feed(26, true);
  CHECK_EQ(anyAction, 1);
  bank.feed(26, false);
  stubAdvance(100);
  bank.feed(26, false);
  bank.setLayer(2);
  bank.feed(26, true);
  CHECK_EQ(anyAction, 1);   // layer 2 explicitly does nothing
  CHECK_EQ(logged, 2);      // both presses were still reported
  (void)any;
}

TEST(buttonbank_layer_switch_does_not_fire_any_press) {
  GaryButtonBank bank;
  int logged = 0, switched = 0;
  bank.bindLayerSwitch(13, 2, [&](uint8_t) { switched++; });
  bank.onAnyPress([&](uint8_t, uint8_t) { logged++; });
  bank.feed(13, true);
  CHECK_EQ(switched, 1);
  CHECK_EQ(logged, 0);
  CHECK_EQ(bank.layer(), 2);
}

TEST(dmx_seed_records_values_without_firing) {
  GaryDmxMap dmx;
  int fired = 0;
  dmx.level(5, [&](int) { fired++; });
  dmx.seed(5, 120);
  CHECK_EQ(fired, 0);
  CHECK_EQ(dmx.value(5), 120);
  dmx.update(5, 120);   // unchanged from the seed
  CHECK_EQ(fired, 0);
  dmx.update(5, 121);
  CHECK_EQ(fired, 1);
}

TEST(dmx_silent_first_frame_avoids_the_startup_burst) {
  GaryDmxMap dmx;
  dmx.setSilentFirstFrame(true);
  std::vector<int> chans;
  dmx.range(1, 512, [&](int ch, int) { chans.push_back(ch); });
  uint8_t frame[20] = {0};
  frame[5] = 10;
  CHECK_EQ(dmx.ingest(frame, 20), 0);   // seeded, nothing fired
  CHECK(chans.empty());
  CHECK_EQ(dmx.value(5), 10);
  frame[5] = 11;
  CHECK_EQ(dmx.ingest(frame, 20), 1);
  CHECK_EQ(chans.size(), (size_t)1);
}

TEST(footstep_reports_when_baseline_is_learned) {
  GaryFootstep::Config cfg;
  cfg.calibrationSamples = 5;
  GaryFootstep f("L", cfg);
  int learned = -1, calls = 0;
  f.onCalibrated([&](int b) { learned = b; calls++; });
  calibrate(f, 2000, 5);
  CHECK_EQ(learned, 2000);
  CHECK_EQ(calls, 1);
  f.reset();
  calibrate(f, 1000, 5);
  CHECK_EQ(learned, 1000);
  CHECK_EQ(calls, 2);
}
