// button-press, rebuilt on Gary. Buttons with two layers ("universes"); every press is a meow
// to somebody in town. Pins 12 and 13 pick the layer.

#include <Gary.h>

GaryComm comm;
GaryButtonBank buttons;
GaryBlink led(GARY_LED_PIN, GARY_LED_ACTIVE_LOW);

// Build an action that sends one message.
GaryButtonBank::Action send(const char* peer, const char* type, const char* command, const char* data = "") {
  return [=]() { comm.tell(peer, type, command, data); };
}

void setup() {
  GaryShell::begin("ButtonPanel");
  led.begin();

  comm.begin("ButtonPress", "Button Press Sender");
  comm.addPeer("audio",   "aa:bb:cc:00:00:01", "audio player");
  comm.addPeer("karen",   "aa:bb:cc:00:00:02", "karen leds");
  comm.addPeer("bubbles", "aa:bb:cc:00:00:03", "bubble machine");

  // Layer buttons. The LED blinks once for layer 1, twice for layer 2.
  buttons.bindLayerSwitch(12, 1, [](uint8_t) { led.blink(1); });
  buttons.bindLayerSwitch(13, 2, [](uint8_t) { led.blink(2); });

  // Same on every layer (layer 0 = any)
  buttons.bind(18, send("audio", "AUDIO", "TRIGGER", "squid-left.wav"), 100);
  buttons.bind(15, send("audio", "AUDIO", "TRIGGER", "squid-right.wav"), 100);

  // Different per layer
  buttons.bind(21, 1, send("karen", "KAREN", "rainbow"), 100);
  buttons.bind(21, 2, send("audio", "AUDIO", "TRIGGER", "Avalanche Maker 3000.wav"), 100);
  buttons.bind(23, 1, send("karen", "KAREN", "yelling"), 100);
  buttons.bind(23, 2, send("audio", "AUDIO", "TRIGGER", "Zap 1.wav"), 100);

  // Layer 1 only
  buttons.bind(27, 1, send("bubbles", "BUBBLES", "STOP_BLOWING"), 100);
  buttons.bind(33, 1, send("bubbles", "BUBBLES", "START_BLOWING"), 200);

  // Explicitly nothing on layer 2 (and no fallback), but the press is still logged below.
  buttons.bindNone(27, 2);
  buttons.bindNone(33, 2);

  // Log every press to the audio player, like the original did.
  buttons.onAnyPress([](uint8_t pin, uint8_t layer) {
    char line[64];
    snprintf(line, sizeof(line), "pin %d on layer %d", pin, layer);
    comm.tell("audio", "LOG", line);
  });
  buttons.begin();

  // Other devices can light our LED.
  comm.router().on("BUTTON_PRESS", "LED_ON", [](const GaryMessage&, const GaryMac&) { led.on(); });
  comm.router().on("BUTTON_PRESS", "LED_OFF", [](const GaryMessage&, const GaryMac&) { led.off(); });
}

void loop() {
  buttons.loop();
  comm.loop();
  led.loop();
}
