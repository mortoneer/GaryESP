#include <Arduino.h>
#include "GaryMac.h"
#include "GaryMessage.h"
#include "GaryRouter.h"
#include "GaryTown.h"
#include "GaryTrail.h"
#include "test.h"

// ---- GaryMac ---------------------------------------------------------------------------

TEST(mac_parses_lower_upper_and_dash) {
  GaryMac m;
  CHECK(GaryMac::parse("3c:8a:1f:9d:58:48", m));
  CHECK_EQ(m.b[0], 0x3c);
  CHECK_EQ(m.b[5], 0x48);
  CHECK_EQ(m.str(), std::string("3C:8A:1F:9D:58:48"));
  CHECK_EQ(m.str(false), std::string("3c:8a:1f:9d:58:48"));
  GaryMac d;
  CHECK(GaryMac::parse("3C-8A-1F-9D-58-48", d));
  CHECK(m == d);
}

TEST(mac_rejects_malformed) {
  GaryMac m;
  CHECK(!GaryMac::parse("", m));
  CHECK(!GaryMac::parse(nullptr, m));
  CHECK(!GaryMac::parse("3c:8a:1f:9d:58", m));
  CHECK(!GaryMac::parse("3c:8a:1f:9d:58:48:00", m));
  CHECK(!GaryMac::parse("3c:8a:1f:9d:58:4g", m));
  CHECK(!GaryMac::parse("3c8a1f9d5848", m));
  CHECK(!GaryMac::parse("3c:8a:1f:9d:58:48 ", m));
}

TEST(mac_failed_parse_leaves_output_untouched) {
  GaryMac m = GaryMac::broadcast();
  CHECK(!GaryMac::parse("nope", m));
  CHECK(m.isBroadcast());
}

// ---- GaryMessage -----------------------------------------------------------------------

TEST(message_parses_each_playground_format) {
  GaryMessage a = GaryMessage::parse("BUBBLES|START_BLOWING");
  CHECK_EQ(a.type, std::string("BUBBLES"));
  CHECK_EQ(a.command, std::string("START_BLOWING"));
  CHECK_EQ(a.data, std::string(""));

  GaryMessage b = GaryMessage::parse("ON_AIR_SIGN|R|120");
  CHECK_EQ(b.command, std::string("R"));
  CHECK_EQ(b.dataInt(), 120);

  GaryMessage c = GaryMessage::parse("DMX|145|200");
  CHECK_EQ(c.commandInt(), 145);
  CHECK_EQ(c.dataInt(), 200);

  GaryMessage d = GaryMessage::parse("AUDIO|TRIGGER|Spongebob High Footstep.wav");
  CHECK_EQ(d.data, std::string("Spongebob High Footstep.wav"));

  GaryMessage e = GaryMessage::parse("HEARTBEAT|bubble-machine|IDLE");
  CHECK_EQ(e.command, std::string("bubble-machine"));
}

TEST(message_data_keeps_extra_delimiters) {
  GaryMessage m = GaryMessage::parse("SCOREBOARD|SET_FROM_JSON|{\"a\":1|2}");
  CHECK_EQ(m.command, std::string("SET_FROM_JSON"));
  CHECK_EQ(m.data, std::string("{\"a\":1|2}"));
}

TEST(message_without_delimiter_is_type_only) {
  GaryMessage m = GaryMessage::parse("PING");
  CHECK_EQ(m.type, std::string("PING"));
  CHECK(m.command.empty());
  CHECK(m.data.empty());
}

TEST(message_round_trips) {
  const char* samples[] = {"PING", "KAREN|rainbow", "ON_AIR_SIGN|R|120", "T||only-data", "A|B|c|d"};
  for (size_t i = 0; i < sizeof(samples) / sizeof(samples[0]); i++) {
    CHECK_EQ(GaryMessage::parse(samples[i]).toString(), std::string(samples[i]));
  }
}

TEST(message_numeric_helpers_fall_back) {
  GaryMessage m = GaryMessage::parse("X|abc|12x");
  CHECK_EQ(m.commandInt(7), 7);
  CHECK_EQ(m.dataInt(9), 9);
  CHECK_EQ(GaryMessage::parse("X").commandInt(5), 5);
  CHECK_EQ(GaryMessage::parse("X|-5").commandInt(), -5);
}

TEST(message_size_limit) {
  GaryMessage ok("T", "C", std::string(240, 'x'));
  GaryMessage big("T", "C", std::string(300, 'x'));
  CHECK(ok.fits());
  CHECK(!big.fits());
}

TEST(message_parses_from_bytes_with_embedded_len) {
  const uint8_t raw[] = {'A', '|', 'B', 'X', 'Y'};
  GaryMessage m = GaryMessage::parse(raw, 3);  // "A|B"
  CHECK_EQ(m.command, std::string("B"));
}

// ---- GaryRouter ------------------------------------------------------------------------

TEST(router_prefers_exact_command_over_type) {
  GaryRouter r;
  std::string hit;
  r.on("BUBBLES", [&](const GaryMessage&, const GaryMac&) { hit = "type"; });
  r.on("BUBBLES", "START_BLOWING", [&](const GaryMessage&, const GaryMac&) { hit = "exact"; });
  CHECK(r.dispatch(GaryMessage::parse("BUBBLES|START_BLOWING"), GaryMac()));
  CHECK_EQ(hit, std::string("exact"));
  CHECK(r.dispatch(GaryMessage::parse("BUBBLES|OTHER"), GaryMac()));
  CHECK_EQ(hit, std::string("type"));
}

TEST(router_order_does_not_matter) {
  GaryRouter r;
  std::string hit;
  r.on("A", "x", [&](const GaryMessage&, const GaryMac&) { hit = "exact"; });
  r.on("A", [&](const GaryMessage&, const GaryMac&) { hit = "type"; });
  r.dispatch(GaryMessage::parse("A|x"), GaryMac());
  CHECK_EQ(hit, std::string("exact"));
}

TEST(router_is_case_insensitive) {
  GaryRouter r;
  int n = 0;
  r.on("KAREN", "rainbow", [&](const GaryMessage&, const GaryMac&) { n++; });
  r.dispatch(GaryMessage::parse("karen|RAINBOW"), GaryMac());
  CHECK_EQ(n, 1);
}

TEST(router_unhandled_and_return_values) {
  GaryRouter r;
  int unhandled = 0;
  r.onUnhandled([&](const GaryMessage&, const GaryMac&) { unhandled++; });
  CHECK(!r.dispatch(GaryMessage::parse("NOPE|x"), GaryMac()));
  CHECK_EQ(unhandled, 1);
}

TEST(router_passes_sender) {
  GaryRouter r;
  GaryMac seen;
  GaryMac from;
  GaryMac::parse("aa:bb:cc:dd:ee:ff", from);
  r.on("A", [&](const GaryMessage&, const GaryMac& f) { seen = f; });
  r.dispatch(GaryMessage::parse("A"), from);
  CHECK(seen == from);
}

TEST(router_throttle_drops_fast_repeats) {
  GaryRouter r;
  int n = 0;
  r.on("SB", "SET", [&](const GaryMessage&, const GaryMac&) { n++; }, 100);
  GaryMessage m = GaryMessage::parse("SB|SET|1");
  CHECK(r.dispatch(m, GaryMac()));  // first goes through
  stubAdvance(50);
  CHECK(r.dispatch(m, GaryMac()));  // swallowed, but still "handled"
  CHECK_EQ(n, 1);
  stubAdvance(60);
  r.dispatch(m, GaryMac());
  CHECK_EQ(n, 2);
}

TEST(router_throttle_applies_in_first_seconds_after_boot) {
  stubSetTime(5);  // 5 ms after boot, less than the throttle delay
  GaryRouter r;
  int n = 0;
  r.on("A", [&](const GaryMessage&, const GaryMac&) { n++; }, 1000);
  r.dispatch(GaryMessage::parse("A"), GaryMac());
  CHECK_EQ(n, 1);
  stubSetTime(100000);
}

// ---- GaryTown --------------------------------------------------------------------------

TEST(town_add_find_resolve) {
  GaryTown t;
  CHECK(t.add("audio", "3c:8a:1f:9d:58:48", "Audio player") != nullptr);
  CHECK(t.add("bad", "zz") == nullptr);
  GaryMac m;
  CHECK(t.resolve("audio", m));
  CHECK_EQ(m.str(), std::string("3C:8A:1F:9D:58:48"));
  CHECK(t.resolve("11:22:33:44:55:66", m));  // raw MAC also works
  CHECK(!t.resolve("nobody", m));
}

TEST(town_add_same_name_updates_instead_of_duplicating) {
  GaryTown t;
  t.add("karen", "8c:4f:00:30:60:9c");
  t.add("karen", "8c:4f:00:30:60:aa");
  CHECK_EQ(t.size(), (size_t)1);
  GaryMac m;
  t.resolve("karen", m);
  CHECK_EQ(m.b[5], 0xaa);
}

TEST(town_respects_capacity) {
  GaryTown t(2);
  CHECK(t.add("a", "00:00:00:00:00:01") != nullptr);
  CHECK(t.add("b", "00:00:00:00:00:02") != nullptr);
  CHECK(t.add("c", "00:00:00:00:00:03") == nullptr);
}

TEST(town_tracks_last_seen_and_online) {
  GaryTown t;
  t.add("karen", "8c:4f:00:30:60:9c");
  CHECK(!t.isOnline("karen"));
  GaryMac m;
  GaryMac::parse("8c:4f:00:30:60:9c", m);
  t.touch(m);
  CHECK(t.isOnline("karen", 1000));
  stubAdvance(2000);
  CHECK(!t.isOnline("karen", 1000));
  CHECK(t.isOnline("karen", 5000));
}

TEST(town_auto_adds_unknown_senders) {
  GaryTown t;
  GaryMac m;
  GaryMac::parse("94:51:dc:34:7f:ec", m);
  GaryPeer* p = t.touch(m);
  CHECK(p != nullptr);
  CHECK_EQ(p->name, std::string("?347fec"));
  t.setAutoAdd(false);
  GaryMac other;
  GaryMac::parse("94:51:dc:34:7f:ed", other);
  CHECK(t.touch(other) == nullptr);
}

TEST(town_never_auto_adds_broadcast) {
  GaryTown t;
  CHECK(t.touch(GaryMac::broadcast()) == nullptr);
}

TEST(town_serialize_round_trip_with_awkward_names) {
  GaryTown t;
  t.add("a,b", "00:00:00:00:00:01", "role;x");
  t.add("100%", "00:00:00:00:00:02", "");
  std::string s = t.serialize();
  GaryTown u;
  CHECK_EQ(u.load(s), (size_t)2);
  CHECK(u.findByName("a,b") != nullptr);
  CHECK_EQ(u.findByName("a,b")->role, std::string("role;x"));
  CHECK(u.findByName("100%") != nullptr);
}

TEST(town_load_skips_garbage) {
  GaryTown t;
  CHECK_EQ(t.load("junk;;x,y,not-a-mac;ok,r,00:00:00:00:00:09"), (size_t)1);
  CHECK(t.findByName("ok") != nullptr);
}

// ---- GaryTrail -------------------------------------------------------------------------

TEST(trail_sends_first_beat_immediately_then_on_interval) {
  GaryTrail trail("bubble-machine");
  std::vector<std::string> sent;
  trail.setSender([&](const GaryMessage& m) { sent.push_back(m.toString()); return true; });
  trail.setStatus([]() { return std::string("IDLE"); });
  trail.setIntervals(10000, 2000);
  trail.loop();
  CHECK_EQ(sent.size(), (size_t)1);
  CHECK_EQ(sent[0], std::string("HEARTBEAT|bubble-machine|IDLE"));
  stubAdvance(5000);
  trail.loop();
  CHECK_EQ(sent.size(), (size_t)1);
  stubAdvance(5000);
  trail.loop();
  CHECK_EQ(sent.size(), (size_t)2);
}

TEST(trail_beats_faster_while_active) {
  GaryTrail trail("x");
  int n = 0;
  trail.setSender([&](const GaryMessage&) { n++; return true; });
  trail.setIntervals(10000, 2000);
  trail.loop();
  trail.setActive(true);
  stubAdvance(2100);
  trail.loop();
  CHECK_EQ(n, 2);
}

TEST(trail_parse) {
  std::string dev, status;
  CHECK(GaryTrail::parse(GaryMessage::parse("HEARTBEAT|bubble-machine|BLOWING_BUBBLES"), dev, status));
  CHECK_EQ(dev, std::string("bubble-machine"));
  CHECK_EQ(status, std::string("BLOWING_BUBBLES"));
  CHECK(!GaryTrail::parse(GaryMessage::parse("KAREN|quiet"), dev, status));
}

// ---- 1.1.0 additions ---------------------------------------------------------------------

TEST(router_runs_every_route_in_the_matching_group) {
  GaryRouter r;
  std::string log;
  r.on("AUDIO", [&](const GaryMessage&, const GaryMac&) { log += "print;"; });
  r.on("AUDIO", [&](const GaryMessage&, const GaryMac&) { log += "led;"; });
  CHECK(r.dispatch(GaryMessage::parse("AUDIO|TRIGGER"), GaryMac()));
  CHECK_EQ(log, std::string("print;led;"));
}

TEST(router_exact_group_hides_type_group_but_runs_all_exact) {
  GaryRouter r;
  std::string log;
  r.on("A", "x", [&](const GaryMessage&, const GaryMac&) { log += "e1;"; });
  r.on("A", "x", [&](const GaryMessage&, const GaryMac&) { log += "e2;"; });
  r.on("A", [&](const GaryMessage&, const GaryMac&) { log += "type;"; });
  r.dispatch(GaryMessage::parse("A|x"), GaryMac());
  CHECK_EQ(log, std::string("e1;e2;"));
  log.clear();
  r.dispatch(GaryMessage::parse("A|y"), GaryMac());
  CHECK_EQ(log, std::string("type;"));
}

TEST(router_throttle_is_per_route_when_several_match) {
  GaryRouter r;
  int fast = 0, slow = 0;
  r.on("A", [&](const GaryMessage&, const GaryMac&) { fast++; });
  r.on("A", [&](const GaryMessage&, const GaryMac&) { slow++; }, 100);
  GaryMessage m = GaryMessage::parse("A");
  r.dispatch(m, GaryMac());
  stubAdvance(10);
  r.dispatch(m, GaryMac());
  CHECK_EQ(fast, 2);
  CHECK_EQ(slow, 1);
}

TEST(message_is_ignores_case_like_the_router) {
  GaryMessage m = GaryMessage::parse("dmx|Next|1");
  CHECK(m.is("DMX"));
  CHECK(m.is("DMX", "NEXT"));
  CHECK(!m.is("DMX", "prev"));
}

TEST(message_to_string_full_keeps_trailing_delimiters) {
  CHECK_EQ(GaryMessage::parse("AUDIO|TRIGGER").toStringFull(), std::string("AUDIO|TRIGGER|"));
  CHECK_EQ(GaryMessage::parse("AUDIO|TRIGGER|x.wav").toStringFull(), std::string("AUDIO|TRIGGER|x.wav"));
  CHECK_EQ(GaryMessage::parse("PING").toStringFull(), std::string("PING||"));
}

TEST(mac_to_string_matches_str) {
  GaryMac m;
  GaryMac::parse("aa:bb:cc:00:00:01", m);
  CHECK_EQ(m.toString(), m.str());
  CHECK_EQ(m.toString(false), std::string("aa:bb:cc:00:00:01"));
}
