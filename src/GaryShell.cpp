#include "GaryShell.h"
#include "GaryLog.h"
#include "GaryVersion.h"
#include <esp_system.h>
#if defined(__has_include)
#if __has_include(<esp_mac.h>)
#include <esp_mac.h>  // esp_read_mac moved here in newer ESP-IDF (Arduino-ESP32 3.x and later)
#endif
#endif


void GaryShell::begin(const char* deviceName, unsigned long baud, bool banner) {
  Serial.begin(baud);
  // USB-CDC boards (C3, S3) drop early prints until the host attaches. Wait a moment,
  // but never hang if nothing is plugged in.
  unsigned long start = millis();
  while (!Serial && millis() - start < 1500) delay(10);

  if (!banner) return;
  Serial.println();
  Serial.println("  @_/   Gary " GARY_VERSION "  meow.");
  Serial.printf("  device: %s\n", deviceName);
  Serial.printf("  mac:    %s\n", mac().str().c_str());
  Serial.printf("  reset:  %s\n", resetReason());
  Serial.printf("  chip:   %s rev %d, %d MHz\n", ESP.getChipModel(), (int)ESP.getChipRevision(),
                (int)ESP.getCpuFreqMHz());
  Serial.println();
}

GaryMac GaryShell::mac() {
  uint8_t raw[6] = {0};
  esp_read_mac(raw, ESP_MAC_WIFI_STA);
  return GaryMac(raw);
}

const char* GaryShell::resetReason() {
  switch (esp_reset_reason()) {
    case ESP_RST_POWERON: return "power on";
    case ESP_RST_SW: return "software reset";
    case ESP_RST_PANIC: return "panic (crash)";
    case ESP_RST_INT_WDT: return "interrupt watchdog";
    case ESP_RST_TASK_WDT: return "task watchdog";
    case ESP_RST_WDT: return "watchdog";
    case ESP_RST_DEEPSLEEP: return "deep sleep wake";
    case ESP_RST_BROWNOUT: return "brownout (check power supply)";
    case ESP_RST_EXT: return "external reset";
    default: return "unknown";
  }
}

void GaryShell::fatal(const char* why, uint8_t ledPin, bool activeLow) {
  pinMode(ledPin, OUTPUT);
  unsigned long lastPrint = 0;
  bool lit = false;
  for (;;) {
    lit = !lit;
    digitalWrite(ledPin, (lit != activeLow) ? HIGH : LOW);
    if (millis() - lastPrint > 3000 || lastPrint == 0) {
      GARY_LOGE("Gary", "FATAL: %s", why);
      lastPrint = millis();
    }
    delay(150);
  }
}
