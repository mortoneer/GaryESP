# Connecting and flashing boards

Notes collected from the playground. Commands for Linux and macOS.

## USB

- Use a **data** cable. Charge-only cables show no port.
- If a board only connects when you hold the connector, the micro-USB socket is worn. Try another cable or board.
- CP210x and CH340 USB-to-serial chips need a driver on some systems. Linux has them built in
  (`sudo apt install linux-modules-extra-$(uname -r)` if missing). On macOS, recent versions often
  work without a driver. If no `/dev/cu.*` port appears when the board is plugged in, install the
  chip vendor's driver (Silicon Labs for CP210x, WCH for CH340).
- ESP32-C3 and S3 boards with native USB appear as `ttyACM*` (Linux) or `/dev/cu.usbmodem*` (macOS).
  WROOM boards with a bridge chip appear as `ttyUSB*` or `/dev/cu.usbserial*`.

## Finding the port

```bash
pio device list                 # any OS
ls /dev/ttyUSB* /dev/ttyACM*    # Linux
ls /dev/cu.usb*                 # macOS
```

Connect one board at a time and compare the list before and after.

## Permissions (Linux)

```bash
sudo usermod -a -G dialout $USER      # then log out and back in
```

If the port is busy, something else has it open (another monitor, the Arduino IDE):

```bash
fuser -k /dev/ttyUSB0
```

## PlatformIO with several boards

One environment per board, each with its own port:

```ini
[env:audio_trigger]
platform = espressif32
board = esp32dev
framework = arduino
upload_port = /dev/ttyESP32_TRIGGER
monitor_port = /dev/ttyESP32_TRIGGER
monitor_speed = 115200
lib_extra_dirs = ~/code/gary
```

```bash
pio run -e audio_trigger -t upload
pio device monitor -p /dev/ttyUSB0 -b 115200
```

The shell helpers in `tools/pio-utils.sh` shorten this: `pu 0` uploads to the first USB serial
device, `pm 0` opens its monitor, `pum 0` does both. They pick the right device path on macOS too.

```bash
source tools/pio-utils.sh
pum 1 115200
```

## Stable names for boards (Linux udev)

When several boards share one machine, `ttyUSB0` and `ttyUSB1` swap depending on plug order. A udev rule gives each board a fixed name.

```bash
udevadm info -a -n /dev/ttyUSB0 | grep -E '{serial}|{idVendor}|{idProduct}' | head -3
```

`/etc/udev/rules.d/99-esp32-boards.rules`:

```
SUBSYSTEM=="tty", ATTRS{idVendor}=="10c4", ATTRS{idProduct}=="ea60", ATTRS{serial}=="<serial>", SYMLINK+="ttyESP32_TRIGGER"
```

```bash
sudo udevadm control --reload-rules && sudo udevadm trigger
ls -la /dev/ttyESP32*
```

Boards with the same CP210x chip often report the same serial. If two boards share one, match on the
USB port path (`KERNELS=="1-1.2"`) instead.

## Boot and upload problems

| Symptom | Try |
|---|---|
| Board not detected | different cable or USB port; hold BOOT while plugging in |
| Upload fails at "Connecting..." | hold BOOT during the connect phase; some boards need BOOT held, RESET tapped, then BOOT released |
| Serial monitor shows garbage | baud mismatch; Gary uses 115200 |
| Boot loop with "Brownout detector" | weak USB port or cable; the reset reason in the Gary banner says `brownout` |
| `analogRead` returns 0 or garbage with Wi-Fi on | the pin is on ADC2; move the sensor to ADC1 (GPIO 32-39) |

## Why station mode?

ESP-NOW needs the Wi-Fi radio running, and the radio has to be in station (or station + AP) mode so
the board has a MAC address and can send. The board does not connect to any network. `GaryComm::begin`
calls `WiFi.mode(WIFI_STA)` and `WiFi.disconnect()` for you, and turns Wi-Fi power save off because it
adds latency to ESP-NOW.

All devices that talk to each other must be on the same Wi-Fi channel. Gary defaults to channel 1.
The bridge that hosts an access point (`GaryBubbleBus`) must use that channel too, or ESP-NOW and the AP
will fight over the radio.

## Pin notes

- GPIO 34-39 are input-only, with no internal pull-up. Use an external resistor for buttons there.
- Do not use `INPUT_PULLDOWN`. It works poorly on the ESP32; use an external pull-down resistor.
- GPIO 0, 2, 12, 15 are strapping pins and can affect boot if held at the wrong level.
  (Pin 12 selects flash voltage on some modules. A button on 12 pulled low is fine; pulled high at boot can prevent booting.)
