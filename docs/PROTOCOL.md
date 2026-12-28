# The meow: wire format

Every device in the playground speaks the same format over ESP-NOW (and over USB serial for the
Raspberry Pi and laptop bridges):

```
TYPE|COMMAND|DATA
```

- `TYPE` routes the message to a subsystem (`KAREN`, `DMX`, `AUDIO`, ...).
- `COMMAND` is optional. It is the action, or for some types an identifier (`DMX|145|200`).
- `DATA` is optional and may contain `|`. Everything after the second `|` is data.
- Payload is UTF-8 text, at most 250 bytes (the ESP-NOW limit).
- Matching of `TYPE` and `COMMAND` is case-insensitive in Gary. Other implementations (Go, Python) should do the same.

`GaryMessage::parse` and `toString` are the reference implementation. Messages round-trip, with one
normalization: trailing empty fields are dropped (`A|B|` becomes `A|B`).

## Types in use

| Type | Format | Sent by -> received by |
|---|---|---|
| `AUDIO` | `AUDIO\|TRIGGER\|<file>` | audio-trigger, button-press -> audio-listener / audio-player |
| `KAREN` | `KAREN\|quiet\|talking\|yelling\|rainbow\|off` | button-press, karen-remote -> karen-leds |
| `BUBBLES` | `BUBBLES\|START_BLOWING`, `STOP_BLOWING`, `SENSOR_ENABLED`, `SENSOR_DISABLED` | button-press -> bubble-machine |
| `ON_AIR_SIGN` | `ON`, `OFF`, `ON_WITH_RAINBOW`, `BRIGHTNESS_UP`, `BRIGHTNESS_DOWN`, `BRIGHTNESS\|<n>`, `R\|<n>`, `G\|<n>`, `B\|<n>` | button-matrix, dmx-sniffer -> on-air-sign |
| `DMX` | `DMX\|<channel>\|<value>` | dmx-sniffer -> scoreboard-leds, dmx-receiver |
| `SCOREBOARD` | `SCOREBOARD\|SET_FROM_JSON\|<json>` | web-controller -> scoreboard-leds |
| `HEARTBEAT` | `HEARTBEAT\|<device>\|<status>` | bubble-machine -> hub (`GaryTrail`) |
| `LOG` | `LOG\|<text>` | button-press -> audio-player |
| `BUTTON_PRESS` | `LED_ON`, `LED_OFF` | any -> button-press |
| `HELLO` | `HELLO\|<mac>` | GaryHub (retired; use `GaryTrail`) |

## Serial relay (USB)

The serial bridge speaks the same lines, one per `\n`:

| Direction | Line |
|---|---|
| radio -> host | `AUDIO\|TRIGGER\|<file>` (any message of a bridged type) |
| host -> radio | `RELAY\|<mac or name>\|<TYPE\|COMMAND\|DATA>` |

Any other line the firmware prints (logs, heartbeat text) is not part of the protocol; hosts should
ignore lines that do not begin with a known type.

## Compatibility notes

- Legacy `GaryComm::onMessage` reported `command = type` when a message had no `|`. `GaryMessage`
  leaves `command` empty. The legacy callback still emulates the old behavior.
- Do not put secrets in messages. ESP-NOW is unencrypted unless you enable peer encryption.
