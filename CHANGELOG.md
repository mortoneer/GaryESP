# Changelog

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
