// karen-webserver, rebuilt on Gary. Hosts a Wi-Fi network; a web page or phone on it can POST
// to /relay and the bridge meows the message to a device in town.
//
//   curl -X POST http://192.168.4.1/relay -H 'X-Gary-Token: change-me' --data 'karen|KAREN|rainbow'
//
// Needs ESPAsyncWebServer and AsyncTCP (see GaryBubbleBus.h).

#include <Gary.h>
#include <GaryBubbleBus.h>

GaryComm comm;
GaryBubbleBus bus(comm);
GaryBlink led(GARY_LED_PIN, GARY_LED_ACTIVE_LOW);

void setup() {
  GaryShell::begin("BubbleBus");
  comm.begin("karen-webserver", "HTTP bridge");
  comm.addPeer("karen", "aa:bb:cc:00:00:02", "karen leds");

  led.begin();
  bus.onRelay([](const char*, const char*) { led.pulse(250); });  // blink while relaying
  bus.setHiddenSsid(true);          // clients must type the network name
  bus.setToken("change-me");        // set a real secret
  bus.setRepeat(1, 250);            // send everything twice, 250 ms apart
  if (!bus.begin("karencomputer", "choose-a-password")) GaryShell::fatal("bridge failed to start");
}

void loop() {
  comm.loop();
  bus.loop();
  led.loop();
}
