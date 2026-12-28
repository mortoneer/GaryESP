// bubble-machine, rebuilt on Gary: obeys BUBBLES|START_BLOWING / STOP_BLOWING and leaves a slime
// trail (HEARTBEAT) every 10 s, every 2 s while blowing.

#include <Gary.h>

#define BUBBLE_PIN 4

GaryComm comm;
GaryTrail trail("bubble-machine");
GaryBlink led(GARY_LED_PIN, GARY_LED_ACTIVE_LOW);
bool blowing = false;

void setBlowing(bool on) {
  blowing = on;
  digitalWrite(BUBBLE_PIN, on ? HIGH : LOW);
  if (on) led.on(); else led.off();
  trail.setActive(on);
  trail.beat();            // tell the hub right away instead of waiting for the interval
  GARY_LOGI("Bubbles", on ? "START blowing" : "STOP blowing");
}

void setup() {
  GaryShell::begin("BubbleMachine");
  led.begin();
  pinMode(BUBBLE_PIN, OUTPUT);
  digitalWrite(BUBBLE_PIN, LOW);

  if (!comm.begin("bubble-machine", "esp-now-hub")) GaryShell::fatal("ESP-NOW failed");
  comm.addPeer("hub", "aa:bb:cc:00:00:01");

  comm.router()
      .on("BUBBLES", "START_BLOWING", [](const GaryMessage&, const GaryMac&) { setBlowing(true); })
      .on("BUBBLES", "STOP_BLOWING", [](const GaryMessage&, const GaryMac&) { setBlowing(false); });

  trail.setSender([](const GaryMessage& m) { return comm.tell("hub", m); });
  trail.setStatus([]() { return std::string(blowing ? "BLOWING_BUBBLES" : "IDLE"); });
  trail.setIntervals(10000, 2000);
}

void loop() {
  comm.loop();
  led.loop();
  trail.loop();
}
