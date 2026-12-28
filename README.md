# GaryESP

> *Meow.*

ESP32 helpers from Bikini Bottom. Gary the snail says one word, and so does every message in this
library. It started as the shared code behind a pile of ESP32 projects (audio triggers, an on-air
sign, a bubble machine, DMX-driven LEDs, a scoreboard) and is now a library you can drop into any
Arduino or PlatformIO project.

```cpp
#include <Gary.h>

GaryComm comm;

void setup() {
  GaryShell::begin("OnAirSign");                       // Serial, banner, MAC, reset reason
  comm.begin("OnAirSign", "On Air Sign");              // ESP-NOW, no router needed
  comm.addPeer("hub", "aa:bb:cc:00:00:01");

  comm.router().on("ON_AIR_SIGN", "ON", [](const GaryMessage&, const GaryMac&) {
    // light up
  });
  comm.meow("hub", "HEARTBEAT", "on-air", "IDLE");     // HEARTBEAT|on-air|IDLE
}

void loop() { comm.loop(); }                           // handlers run here
```

## Install

PlatformIO (`platformio.ini`):

```ini
lib_deps =
    https://github.com/mortoneer/GaryESP.git
```

For local development next to your projects, use `lib_extra_dirs` or a symlink:

```ini
lib_extra_dirs = ~/code/gary
```

Arduino IDE: install the folder as a library. Requires the ESP32 board package (Arduino-ESP32 2.x or 3.x).

## What is in the shell

| Module | What it does | Replaces (hand-rolled code in the original projects) |
|---|---|---|
| **GaryComm** | ESP-NOW transport: peers by name, retries, channel drift fix, receive queue | `lib/GaryComm` |
| **GaryMessage** | `TYPE\|COMMAND\|DATA` parse and build | hand-rolled `indexOf('\|')` in every project |
| **GaryRouter** | `on("TYPE", "COMMAND", handler)`, case-insensitive, per-route throttle | `strcmp`/`sscanf` chains, `std::map` of actions |
| **GaryTown** | Named peer directory, last-seen, persistence string | MAC string + byte array pairs, `KarenComm` registry, `GaryHub` |
| **GaryTrail** | Heartbeat with fast/slow interval | bubble-machine's hand-built heartbeat |
| **GaryTimers** | `GaryEvery`, `GaryThrottle`, `GaryDebounce`, `GarySettle`, `GaryOneShot` | `GaryTimer`, `GaryThrottle`, `GaryDebounce`, `millis()` bookkeeping |
| **GaryButton** | Debounced button, long press, layered `GaryButtonBank`, matrix `GaryKeypad` | button-press, button-matrix |
| **GaryFootstep** | Adaptive-baseline step detector for pressure sensors | audio-trigger `StepDetector.h` |
| **GaryBlink** | Non-blocking status LED that knows its polarity | `delay()` blinking, `LED_ON_STATE` macros |
| **GaryMood** | Named state machine with enter/update/exit; bind to messages | karen-leds enum + switch, `KarenComm` string conversion |
| **GaryDmx** | Channel -> trigger / level / range, frame diffing, rate limiting | scoreboard `Dmx.h`, dmx-receiver, dmx-sniffer |
| **GaryPineapple** | Typed settings in NVS that only write on change | `Preferences` boilerplate in on-air-sign, karen-computer |
| **GaryConsole** | Serial command console with `help` | audio-trigger "recalibrate" |
| **GaryRelay** | Serial <-> ESP-NOW bridges | audio-listener-serial |
| **GaryShell** | Boot banner, STA MAC before Wi-Fi, board LED defaults, `fatal()` | `LED_PIN` per-board flags |
| **GaryLog** | `GARY_LOGI("Tag", ...)`, levels, pluggable sink | `Serial.printf("[Tag] ...")` |
| **GaryJellyfish** *(optional, FastLED)* | Segments by 1-based address, effects, show-only-when-changed | karen-leds, on-air-sign, dmx-receiver |
| **GaryBubbleBus** *(optional, ESPAsyncWebServer)* | HTTP -> ESP-NOW bridge with token and CORS | karen-webserver |

`#include <Gary.h>` gives you everything except the two optional modules, which have to be included
by name so their dependencies stay optional:

```cpp
#include <GaryJellyfish.h>   // needs FastLED
#include <GaryBubbleBus.h>   // needs ESPAsyncWebServer + AsyncTCP
```

## Examples

Each example is a small real-world project (on-air sign, bubble machine, LED sign, footstep sounds, DMX) built on Gary.

| Example | Project | Shows |
|---|---|---|
| `HelloBikiniBottom` | | two boards meowing at each other |
| `OnAirSign` | on-air-sign | router, `GaryPineapple`, `GaryJellyfish` |
| `ButtonPanel` | button-press | `GaryButtonBank` layers, peers by name |
| `FootstepTrigger` | audio-trigger | `GaryFootstep`, `GaryConsole` |
| `KarenMoods` | karen-leds | `GaryMood` + `GaryJellyfish` segments and effects |
| `DmxReceiver` | dmx-receiver, scoreboard Dmx.h | `GaryDmxMap` |
| `BubbleMachine` | bubble-machine | `GaryTrail`, router chaining |
| `SerialBridge` | audio-listener-serial | `GaryRelay`, `GaryConsole` |
| `BubbleBusBridge` | karen-webserver | `GaryBubbleBus` |

## Things worth knowing

**Handlers run in `loop()`.** ESP-NOW delivers messages on the Wi-Fi task, where `Serial`,
`FastLED.show()` and `delay()` are unsafe. `GaryComm` queues packets (16 deep) and runs your
handlers from `comm.loop()`. A sketch that never calls `loop()` can opt out with
`comm.setDispatch(GaryComm::Dispatch::Immediate)`, which restores the old behavior.

**One `GaryComm` per device.** ESP-NOW has one receive callback. A second instance's `begin()` fails.

**Never `INPUT_PULLDOWN`.** It works poorly on the ESP32. `GaryButton` uses `INPUT_PULLUP` with the
button to GND. For an active-high button, use an external pull-down resistor.

**ADC2 and Wi-Fi.** `analogRead` on ADC2 pins fails while Wi-Fi is on. Put sensors on ADC1 (GPIO 32-39).

**Flash wear.** `GaryValue` and `GaryPineapple::put` skip the write if the value is unchanged.

**C++11.** The library builds with the `gnu++11` that Arduino-ESP32 2.x uses.

**Message size.** ESP-NOW carries 250 bytes. `GaryMessage::fits()` checks, and `GaryComm::tell` refuses
oversized messages instead of sending a truncated one.

## Docs

- [`docs/PROTOCOL.md`](docs/PROTOCOL.md): the wire format, with the message types the playground uses
- [`docs/MIGRATION.md`](docs/MIGRATION.md): upgrading from the pre-1.0 `GaryComm` / `GaryTimer` / `KarenComm` libraries
- [`docs/BOARDS.md`](docs/BOARDS.md): connecting boards, ports, udev names, PlatformIO tips
- [`docs/OUTLINE.md`](docs/OUTLINE.md): why the library is shaped this way

## Development

```bash
make test                      # native unit tests, no ESP32 needed
tools/check-examples.sh        # compile every example for esp32dev and esp32-c3
source tools/pio-utils.sh      # pu 0 / pm 0 / pum 0 helpers
```

## License

MIT. Gary the Snail and SpongeBob SquarePants belong to Nickelodeon/Paramount. This project is a
fan-themed naming scheme and is not affiliated with or endorsed by them.
