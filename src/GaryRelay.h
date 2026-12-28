#ifndef GARY_RELAY_H
#define GARY_RELAY_H

// GaryRelay: bridges between a serial port and ESP-NOW. The audio-listener-serial project is
// the wireless end of a Raspberry Pi: sound triggers arrive over ESP-NOW and are printed to
// USB serial; the Pi can send RELAY|MAC|payload back out.
//
//   GaryRelay::serialToNow(console, comm);
//       console command  RELAY|aa:bb:cc:dd:ee:ff|KAREN|rainbow   ->  ESP-NOW "KAREN|rainbow"
//
//   GaryRelay::nowToSerial(comm.router(), Serial, "AUDIO");
//       ESP-NOW "AUDIO|TRIGGER|squid.wav"  ->  one line on Serial: AUDIO|TRIGGER|squid.wav
//
// The MAC in RELAY may also be a town name ("karen").

#include <Arduino.h>
#include "GaryComm.h"
#include "GaryConsole.h"
#include "GaryLog.h"

class GaryRelay {
 public:
  static void serialToNow(GaryConsole& console, GaryComm& comm) {
    GaryComm* c = &comm;
    console.on("RELAY", "RELAY|<mac or name>|<payload>  send payload over ESP-NOW",
               [c](const std::string& args) {
                 size_t bar = args.find('|');
                 if (bar == std::string::npos || bar == 0 || bar + 1 >= args.size()) {
                   GARY_LOGE("Relay", "expected RELAY|MAC|PAYLOAD");
                   return;
                 }
                 std::string target = args.substr(0, bar);
                 GaryMessage msg = GaryMessage::parse(args.substr(bar + 1));
                 if (c->tell(target.c_str(), msg)) {
                   GARY_LOGI("Relay", "relayed '%s' to %s", msg.toString().c_str(), target.c_str());
                 } else {
                   GARY_LOGE("Relay", "relay to %s failed", target.c_str());
                 }
               });
  }

  // Print every message of `type` as a single line on `out`. The line is the original wire
  // format, so host software can split on '|'.
  static void nowToSerial(GaryRouter& router, Stream& out, const char* type) {
    Stream* s = &out;
    router.on(type, [s](const GaryMessage& m, const GaryMac&) { s->println(m.toString().c_str()); });
  }
};

#endif  // GARY_RELAY_H
