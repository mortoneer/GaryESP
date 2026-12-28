# Gary: library outline

Gary is the snail. He says "meow", leaves a slime trail, and lives in a pineapple.
This library takes the patterns that repeat across the author's ESP32 projects (a private
collection called esp32-playground; project names below refer to it) and
turns them into modules that any project can include.

## What repeats across the projects

| Pattern seen in the playground | Where | Module |
|---|---|---|
| ESP-NOW setup, peers, retries, channel drift | every project (`lib/GaryComm`) | `GaryComm` |
| Hand-parsed `TYPE\|COMMAND\|DATA` strings | on-air-sign, dmx-receiver, scoreboard, bubble-machine, karen-* | `GaryMessage` |
| `strcmp`/`sscanf` if-chains and `std::map` of actions | on-air-sign, scoreboard `Comm.h`, karen | `GaryRouter` |
| MAC strings copied into byte arrays by hand | button-press, audio-trigger, dmx-sniffer, button-matrix | `GaryMac`, `GaryTown` |
| Registry of known devices with last-seen | `KarenComm`, `gary/GaryHub.h` (EEPROM) | `GaryTown` |
| Periodic `HEARTBEAT\|name\|state` | bubble-machine, audio-listener | `GaryTrail` |
| Throttle / debounce / interval | `lib/GaryTimer`, everywhere | `GaryTimers` |
| Debounced buttons, "universes" (layers), matrix keypad | button-press, button-matrix | `GaryButton` |
| Adaptive-baseline pressure step detection | audio-trigger `StepDetector.h` | `GaryFootstep` |
| Persisted settings in NVS | on-air-sign, karen-computer `StateManager` | `GaryPineapple` |
| Named states with enter/update/exit, set by message | karen-leds, karen-computer | `GaryMood` |
| LED segments by 1-based address, rainbow/twinkle/chase effects, startup animation | karen-*, on-air-sign, dmx-receiver, scoreboard | `GaryJellyfish` |
| DMX channel -> trigger or level, change detection, rate limiting | scoreboard `Dmx.h`, dmx-receiver, dmx-sniffer | `GaryDmx` |
| Serial commands (`recalibrate`, `RELAY\|MAC\|payload`) | audio-trigger, audio-listener-serial | `GaryConsole`, `GaryRelay` |
| HTTP POST -> ESP-NOW relay with CORS | karen-webserver | `GaryBubbleBus` |
| Status LED with per-board polarity (C3 pin 8 active-low, WROOM pin 2 active-high) | audio-listener, bubble-machine, button-press | `GaryBlink`, `GaryShell` |
| `[Tag] message` logging, MAC banner at boot | everywhere | `GaryLog`, `GaryShell` |
| `pu 0` / `pm 0` / `pum 0` shell helpers, udev notes | `bin/pio-utils.sh`, README | `tools/`, `docs/BOARDS.md` |

## Module map (Bikini Bottom edition)

| Module | Plain English | Theme |
|---|---|---|
| `GaryComm` | ESP-NOW transport | Gary only speaks "meow". Every message is a meow (`comm.meow(...)`). |
| `GaryMessage` | `TYPE\|COMMAND\|DATA` wire format | The meow itself. |
| `GaryRouter` | Dispatch messages to handlers | The Krusty Krab order window. |
| `GaryTown` | Named peer directory with last-seen | Bikini Bottom's phone book. |
| `GaryTrail` | Heartbeat and presence | Gary's slime trail shows where he has been. |
| `GaryMac` | MAC parse/format | Addresses on the street. |
| `GaryTimers` | Throttle, Debounce, Every, Settle, OneShot | Snail pace. |
| `GaryButton` | Button, layered button bank, matrix keypad | The buttons on Mermaid Man's console. |
| `GaryFootstep` | Adaptive step detector for pressure sensors | The squishy footsteps. |
| `GaryPineapple` | Persisted settings (NVS), wear-safe | Home is a pineapple under the sea. |
| `GaryMood` | State machine with enter/update/exit | Gary's moods: quiet, talking, yelling, rainbow. |
| `GaryJellyfish` | FastLED segments and effects (optional) | Jellyfish Fields. |
| `GaryDmx` | DMX channel map, triggers and levels | |
| `GaryConsole` | Serial command console | Mermaid Man's console. |
| `GaryRelay` | Serial <-> ESP-NOW bridges | The Bubble Bus's little brother. |
| `GaryBubbleBus` | HTTP -> ESP-NOW bridge (optional) | The Bubble Bus carries messages to town. |
| `GaryBlink` | Non-blocking status LED | Gary's eye stalks. |
| `GaryShell` | Board bring-up, banner, LED polarity | Every snail needs a shell. |
| `GaryLog` | Tagged leveled logging | Squidward's complaint department. |

## Design rules

1. **Wire compatible.** The protocol stays `TYPE|COMMAND|DATA` over ESP-NOW, so new and old firmware talk to each other.
2. **Pure logic is separated from hardware.** Parsing, routing, timers, step detection, DMX mapping, and the
   state machine compile and run natively (`make test`) with no ESP32.
3. **Handlers run in `loop()`**, not in the Wi-Fi task. Receive callbacks push into a queue.
   (`Dispatch::Immediate` is available for sketches that never call `loop()`.)
4. **C++11 only.** Arduino-ESP32 2.x builds with `gnu++11`.
5. **Optional dependencies stay optional.** `GaryJellyfish` needs FastLED and `GaryBubbleBus` needs
   ESPAsyncWebServer. Neither is pulled in by `#include <Gary.h>`.
6. **No `INPUT_PULLDOWN`.** It does not work well on the ESP32. `GaryButton` uses
   `INPUT_PULLUP` (active-low) or plain `INPUT` with an external pull-down.
7. **Flash wear.** `GaryPineapple` writes only when a value changes.

## Deliberately not extracted

- `haystack-experiment` (BLE advertising experiment, unrelated to the messaging stack).
- `audio-player` (Go, Raspberry Pi) and `for-laptop` (Python). They are the host side of the protocol.
  `docs/PROTOCOL.md` documents the wire format so they can share it.
- `scoreboard-leds` game/scene logic and `karen-leds` layouts. Those are application code; the library supplies the pieces they are built from.

## Build order

1. Foundations: `GaryMac`, `GaryMessage`, `GaryLog`, `GaryTimers`
2. Messaging: `GaryRouter`, `GaryTown`, `GaryComm`, `GaryTrail`
3. Inputs: `GaryButton`, `GaryFootstep`, `GaryBlink`
4. Logic: `GaryMood`, `GaryDmx`, `GaryPineapple`
5. Outputs: `GaryJellyfish`
6. Bridges: `GaryConsole`, `GaryRelay`, `GaryBubbleBus`, `GaryShell`
7. Examples, native tests, docs, publish metadata
