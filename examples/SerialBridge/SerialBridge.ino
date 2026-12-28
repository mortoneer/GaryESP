// audio-listener-serial, rebuilt on Gary. This board is the radio for a Raspberry Pi or laptop
// plugged in over USB:
//   ESP-NOW  AUDIO|TRIGGER|<sound>                      ->  one line on USB serial
//   USB serial  RELAY|<mac or name>|<TYPE|COMMAND|DATA>  ->  sent over ESP-NOW
// A heartbeat line is printed every 5 s so the host knows the bridge is alive.

#include <Gary.h>

GaryComm comm;
GaryConsole console;
GaryBlink led(GARY_LED_PIN, GARY_LED_ACTIVE_LOW);
GaryEvery heartbeat(5000);

void setup() {
  // The host parses these lines, so no banner and only warnings from the logger.
  GaryShell::begin("SerialBridge", 115200, /*banner=*/false);
  led.begin();
  GaryLog::setLevel(GaryLevel::Warn);

  comm.begin("AudioListenerSerial", "Serial Trigger Controller");
  console.attach(Serial);
  GaryRelay::serialToNow(console, comm);                   // host -> radio
  // radio -> host: only AUDIO|TRIGGER, at most one line per 100 ms, always "AUDIO|TRIGGER|<effect>"
  GaryRelay::nowToSerial(comm.router(), Serial, "AUDIO", "TRIGGER", 100, /*padFields=*/true);
  comm.router().on("AUDIO", "TRIGGER", [](const GaryMessage&, const GaryMac&) { led.pulse(20); });  // both routes run
}

void loop() {
  console.loop();
  comm.loop();
  led.loop();
  heartbeat.run([]() { Serial.println("[Audio Listener Serial] I am ready."); });
}
