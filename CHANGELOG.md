# Changelog

## 1.1.1

- Fix: build error on newer Arduino-ESP32 cores (`esp_read_mac` / `ESP_MAC_WIFI_STA` not declared).
  `GaryComm.cpp` and `GaryShell.cpp` now include `<esp_mac.h>` when it exists.
- CI: pin FastLED to 3.10.10 for the examples (3.10.3 and 3.9.x do not build on the newest core),
  update the GitHub actions, and print compiler errors in the log when an example fails.

## 1.1.0

Fixes and additions from migrating 13 projects onto 1.0. Existing 1.0 code keeps working except
for the two behavior changes marked below.

Behavior changes
- **GaryRouter:** every route in the matching group now runs. Before, a second `on("AUDIO", ...)`
  was silently ignored because only the first type-only route fired. Exact `(type, command)` routes
  still hide type-only routes for that message.
- **GaryButtonBank:** `onAnyPress` no longer fires for layer-switch buttons (`bindLayerSwitch`).

Added
- `GaryButtonBank(false)` for active-high buttons (external pull-down), and `bindNone(pin, layer)` for
  "nothing on this layer, but still report the press".
- `GaryMessage::is()` is now case-insensitive, matching the router. New `toStringFull()` keeps the
  trailing delimiters (`AUDIO|TRIGGER|`).
- `GaryRelay::nowToSerial(router, out, type, command, throttleMs, padFields)`: command filter,
  throttle, and always-three-fields output.
- `GaryComm::tellRaw(peer, text)` sends free-form text with no TYPE|COMMAND|DATA structure.
- `GaryDmxMap::seed()`, `seedFrame()`, `setSilentFirstFrame()`: start in sync without a burst of
  handler calls on the first frame.
- `GaryBubbleBus::setHiddenSsid()` and `onRelay()` (blink an LED when a message goes out).
- `GaryJellyfish::bindMood(mood, name, fx, brightness)` for a per-mood brightness; `setColor()` on
  `GaryAlternate` and `setColors()` on `GaryChase`.
- `GaryFootstep::onCalibrated()`, `GaryMac::toString()`.

## 1.0.0

First release. Extracted and generalized from the author's collection of ESP32 projects (audio triggers, an on-air sign, a bubble machine, DMX LEDs, a scoreboard).

- `GaryComm` (ESP-NOW with named peers, receive queue, retry, channel drift fix, Arduino-ESP32 2.x and 3.x)
- `GaryMessage`, `GaryRouter`, `GaryTown`, `GaryTrail`, `GaryMac`
- `GaryTimers`: `GaryEvery`, `GaryThrottle`, `GaryDebounce`, `GarySettle`, `GaryOneShot`
- `GaryButton`, `GaryButtonBank` (layers), `GaryKeypad`, `GaryFootstep`, `GaryBlink`
- `GaryMood`, `GaryDmxMap`, `GaryPineapple`
- `GaryConsole`, `GaryRelay`, `GaryShell`, `GaryLog`
- Optional: `GaryJellyfish` (FastLED), `GaryBubbleBus` (ESPAsyncWebServer)
- Native unit tests (`make test`), nine examples, migration guide, wire-format spec
