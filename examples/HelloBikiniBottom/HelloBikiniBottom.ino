// The smallest Gary sketch. Flash it on two boards. Each one meows at the other every
// 5 seconds and prints whatever it hears. No wiring needed.
//
// 1. Flash the first board and read its MAC from the banner.
// 2. Put that MAC in OTHER_BOARD on the second board (and the second board's MAC in the first).
// 3. Open both serial monitors.

#include <Gary.h>

const char* OTHER_BOARD = "ff:ff:ff:ff:ff:ff";  // broadcast: reaches every Gary nearby. Replace with a real MAC.

GaryComm comm;
GaryEvery everyFiveSeconds(5000);
GaryBlink led(GARY_LED_PIN, GARY_LED_ACTIVE_LOW);

void setup() {
  GaryShell::begin("HelloBikiniBottom");
  led.begin();

  comm.begin("hello", "Hello example");
  comm.addPeer("friend", OTHER_BOARD);

  // Every "HELLO|<anything>" message lands here.
  comm.router().on("HELLO", [](const GaryMessage& m, const GaryMac& from) {
    GARY_LOGI("Hello", "%s says: %s", from.str().c_str(), m.command.c_str());
    led.blink(2);
  });

  // Anything we do not have a handler for.
  comm.router().onUnhandled([](const GaryMessage& m, const GaryMac&) {
    GARY_LOGW("Hello", "no handler for '%s'", m.toString().c_str());
  });
}

void loop() {
  comm.loop();   // handlers run here
  led.loop();
  everyFiveSeconds.run([]() { comm.meow("friend", "HELLO", "meow"); });
}
