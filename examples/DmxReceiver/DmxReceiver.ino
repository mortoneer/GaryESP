// dmx-receiver / scoreboard Dmx.h, rebuilt on Gary. Receives "DMX|channel|value" meows from
// the dmx-sniffer and maps channels to actions. No DMX hardware on this board.
//
// The sniffer side is sketched at the bottom of this file.

#include <Gary.h>

GaryComm comm;
GaryDmxMap dmx;

uint8_t r = 0, g = 0, b = 0, level = 0;

void setup() {
  GaryShell::begin("DmxReceiver");

  // Levels: every change, including to zero.
  dmx.level(146, [](int v) { r = v; GARY_LOGI("DMX", "red %d", v); });
  dmx.level(147, [](int v) { g = v; GARY_LOGI("DMX", "green %d", v); });
  dmx.level(148, [](int v) { b = v; GARY_LOGI("DMX", "blue %d", v); });
  dmx.level(145, [](int v) { level = v; GARY_LOGI("DMX", "brightness %d", v); });

  // Triggers: only when the channel changes to a value above zero (a fader pushed up = one press).
  dmx.trigger(152, [](int) { GARY_LOGI("DMX", "next scene"); });
  dmx.trigger(151, [](int) { GARY_LOGI("DMX", "previous scene"); });

  // Anything in a range.
  dmx.range(1, 64, [](int ch, int v) { GARY_LOGD("DMX", "ch %d = %d", ch, v); });

  comm.begin("DMXReceiver", "DMX Receiver");
  GaryDmxMap::bind(dmx, comm.router());   // DMX|<channel>|<value> -> dmx.update()
}

void loop() {
  comm.loop();
}

/* Sniffer side (needs the esp_dmx library and an RS-485 transceiver):

   GaryDmxMap sniffMap;
   sniffMap.setMinInterval(100);                    // at most 10 frames/s; changes are deferred, not lost
   sniffMap.range(145, 160, [](int ch, int v) {     // forward only the channels we care about
     comm.tell("scoreboard", GaryDmxMap::toMessage(ch, v));
   });

   loop():
     dmx_packet_t packet;
     if (dmx_receive(DMX_PORT, &packet, DMX_TIMEOUT_TICK) && !packet.err) {
       dmx_read(DMX_PORT, frame, packet.size);
       sniffMap.ingest(frame, packet.size);
     }
*/
