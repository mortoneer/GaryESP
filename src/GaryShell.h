#ifndef GARY_SHELL_H
#define GARY_SHELL_H

// GaryShell: every snail needs a shell. Board bring-up in one call, plus per-board defaults.
//
//   void setup() {
//     GaryShell::begin("OnAirSign");            // Serial, banner (name, MAC, reset reason)
//     GaryBlink led(GARY_LED_PIN, GARY_LED_ACTIVE_LOW);
//     ...
//   }
//
// Board defaults (override with -DGARY_LED_PIN=... -DGARY_LED_ACTIVE_LOW=... in build_flags,
// or the playground's old -DLED_PIN / -DLED_ON_STATE flags):
//
//   ESP32-C3 devkit:  LED on pin 8, active low
//   everything else:  LED on pin 2, active high  (ESP32-WROOM devkit)

#include <Arduino.h>
#include "GaryMac.h"

#ifndef GARY_LED_PIN
#  ifdef LED_PIN
#    define GARY_LED_PIN LED_PIN
#  elif defined(CONFIG_IDF_TARGET_ESP32C3)
#    define GARY_LED_PIN 8
#  else
#    define GARY_LED_PIN 2
#  endif
#endif

#ifndef GARY_LED_ACTIVE_LOW
#  if defined(LED_ON_STATE)
#    define GARY_LED_ACTIVE_LOW (LED_ON_STATE == LOW)
#  elif defined(CONFIG_IDF_TARGET_ESP32C3)
#    define GARY_LED_ACTIVE_LOW true
#  else
#    define GARY_LED_ACTIVE_LOW false
#  endif
#endif

class GaryShell {
 public:
  // Starts Serial, waits briefly for USB serial to attach, and prints the boot banner.
  static void begin(const char* deviceName, unsigned long baud = 115200, bool banner = true);

  // This board's Wi-Fi station MAC. Works before Wi-Fi is started, unlike WiFi.macAddress().
  static GaryMac mac();

  // Human-readable reason for the last reset ("power on", "brownout", "panic", ...).
  static const char* resetReason();

  // Something is badly wrong: blink the LED forever and print `why` every few seconds.
  static void fatal(const char* why, uint8_t ledPin = GARY_LED_PIN, bool activeLow = GARY_LED_ACTIVE_LOW);
};

#endif  // GARY_SHELL_H
