# Migrating from the pre-1.0 libraries to Gary

The pre-1.0 libraries were `GaryComm` 0.5, `GaryTimer`/`GaryThrottle`/`GaryDebounce` and `KarenComm`. The old `GaryComm` API still works. You can move a project over one call at a time.

## 1. Swap the library

Remove the old `lib_extra_dirs` line. The old `lib/` folder and GaryESP both provide `GaryComm.h`,
so keeping both makes the build pick one at random. If your old path no longer exists (for example on
a new machine), the project fails with `GaryComm.h: No such file`. That is the same problem from the
other side.

`platformio.ini`:

```diff
-lib_extra_dirs = ~/code/esp32-playground/lib
+lib_extra_dirs = ~/code/gary
```

Includes:

```diff
-#include <GaryComm.h>
-#include <GaryThrottle.h>
-#include <GaryDebounce.h>
+#include <Gary.h>
```

(`GaryThrottle` and `GaryDebounce` keep their names and their `run`/`trigger`/`update` API.)

## 2. What changes

| Old | New | Notes |
|---|---|---|
| `gary.begin(name, sender)` | `comm.begin(name, role)` | now returns `bool` |
| `gary.macStringToBytes(str, bytes); gary.registerPeer(bytes);` | `comm.addPeer("name", "mac")` | |
| `gary.sendMessage(macBytes, "TYPE\|CMD")` | `comm.tell("name", "TYPE", "CMD")` | also `meow()` |
| `gary.onEvent(cb)` with `strcmp` chains | `comm.router().on("TYPE", "CMD", handler)` | `onEvent` still works |
| `gary.onMessage(cb)` | `comm.router()` or `comm.onReceive(cb)` | `onMessage` still works, legacy argument shape |
| `GaryTimer::ready()/run()` | `GaryEvery` | |
| `GaryTimer::throttle()` | `GaryThrottle` | |
| `GaryTimer::debounce()` | `GarySettle` | trailing-edge: input must be stable |
| `Preferences` get/put by hand | `GaryPineapple` + `GaryValue<T>` | |
| `KarenComm` + `KarenState` enum | `GaryMood` + `mood.bind(router, "KAREN")` | `KAREN\|state` messages are unchanged |
| `FootStepDetector` | `GaryFootstep` | thresholds are in `GaryFootstep::Config` |
| `Serial.printf("[Tag] ...")` | `GARY_LOGI("Tag", ...)` | |

## 3. Behavior differences to know about

1. **Handlers run in `loop()`**, not on the Wi-Fi task. If a sketch (the scoreboard) never calls
   `gary.loop()`, either call `comm.loop()` from the main loop or set
   `comm.setDispatch(GaryComm::Dispatch::Immediate)`.
2. **`GaryThrottle` lets the first call through** even in the first `delay` ms after boot. The old
   class started with `lastRunTime = 0`, so a 1000 ms throttle blocked the first second.
3. **Callbacks are per instance**, not static. The old `GaryComm` stored callbacks in statics shared by
   every instance, which is why `KarenComm` could not coexist with another `GaryComm`.
4. **Auto-registration** of unknown senders as ESP-NOW peers is gone; a peer is registered the first time
   you send to it. Replies still work.
5. **Unknown peers are an error.** `comm.tell("typo", ...)` logs and returns `false`; it does not send.
6. **No blocking retries on success.** Retries (default 3, 50 ms apart) only happen when
   `esp_now_send` itself returns an error.
7. **Router groups.** Since 1.1, if several routes match a message at the same level (for example two
   `on("AUDIO", ...)` handlers), all of them run. In 1.0 only the first did.
8. `GaryHub` (EEPROM device list) is replaced by `GaryTown`. Its `HELLO|<mac>` handshake is replaced by
   `GaryTrail` heartbeats and `GaryTown::touch`, which runs on every received message.

## 4. Worked example: on-air-sign

Before (about 180 lines): `strcmp`/`sscanf` chain, `Preferences` keys, blocking rainbow loop.
After: see `examples/OnAirSign/OnAirSign.ino`, about 80 lines with the same messages.

## 5. Projects and what they pull in

| Project | Modules |
|---|---|
| audio-trigger | `GaryComm`, `GaryFootstep`, `GaryThrottle`, `GaryConsole`, `GaryBlink` |
| audio-listener (serial) | `GaryComm`, `GaryRelay`, `GaryConsole`, `GaryEvery` |
| button-press | `GaryComm`, `GaryButtonBank`, `GaryBlink` |
| button-matrix | `GaryComm`, `GaryKeypad`, `GaryRouter` |
| bubble-machine | `GaryComm`, `GaryTrail`, `GaryBlink` |
| dmx-sniffer | `GaryComm`, `GaryDmxMap` (`ingest`, `setMinInterval`) |
| dmx-receiver, scoreboard-leds | `GaryComm`, `GaryDmxMap`, `GaryRouter`, `GaryJellyfish` |
| karen-leds / karen-computer | `GaryComm`, `GaryMood`, `GaryJellyfish`, `GaryPineapple` |
| on-air-sign | `GaryComm`, `GaryRouter`, `GaryPineapple`, `GaryJellyfish` |
| karen-webserver | `GaryComm`, `GaryBubbleBus` |
