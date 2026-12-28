// audio-trigger, rebuilt on Gary. Two pressure sensors (one per foot) send a sound trigger to
// the audio player on each step. Type "recalibrate" in the serial monitor to relearn the baselines.
//
// Wiring: sensors on ADC1 pins 36 and 39 (ADC2 does not work while Wi-Fi is on).

#include <Gary.h>

#define LEFT_PIN 36
#define RIGHT_PIN 39

GaryComm comm;
GaryFootstep left("Left"), right("Right");
GaryThrottle sendLimit(50);       // one trigger per 50 ms across both feet
GaryBlink led(GARY_LED_PIN, GARY_LED_ACTIVE_LOW);
GaryConsole console;
GaryEvery debugPrint(250);
bool debug = true;

void step(const char* sound) {
  led.pulse(50);
  if (sendLimit.trigger()) comm.tell("audio", "AUDIO", "TRIGGER", sound);
}

void setup() {
  GaryShell::begin("FootstepTrigger");
  led.begin();
  pinMode(LEFT_PIN, INPUT);
  pinMode(RIGHT_PIN, INPUT);

  comm.begin("AudioTrigger", "Dual Foot Pressure Sensor Controller");
  comm.addPeer("audio", "aa:bb:cc:00:00:01", "audio player");

  console.attach(Serial);
  console.on("recalibrate", "learn both baselines again; stand still", [](const std::string&) {
    left.reset();
    right.reset();
    Serial.println("Recalibrating. Stand still for a moment.");
  });
  console.on("debug", "toggle the live readings", [](const std::string&) { debug = !debug; });
}

void loop() {
  console.loop();
  comm.loop();
  led.loop();

  int l = analogRead(LEFT_PIN);
  delayMicroseconds(150);           // let the ADC mux settle between channels
  int r = analogRead(RIGHT_PIN);

  if (left.update(l)) step("squid-left.wav");
  if (right.update(r)) step("squid-right.wav");

  if (debug && debugPrint.ready()) {
    char a[80], b[80];
    Serial.printf("%s  |  %s\n", left.describe(a, sizeof(a), l), right.describe(b, sizeof(b), r));
  }
  delay(1);
}
