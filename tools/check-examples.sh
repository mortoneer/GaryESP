#!/bin/bash
# Compile every example for esp32dev and the C3 to prove the library and examples build.
#   tools/check-examples.sh                 # all examples, both boards
#   tools/check-examples.sh KarenMoods      # one example
#
# FastLED and ESPAsyncWebServer examples need those libraries. Point at local copies with
#   FASTLED_DIR=/path/to/FastLED ASYNC_DIRS="/path/AsyncTCP /path/ESPAsyncWebServer" tools/check-examples.sh
# or leave them unset and PlatformIO will download from the registry.

set -u
cd "$(dirname "$0")/.."
PIO="${PIO:-$(command -v pio || echo "$HOME/.platformio/penv/bin/pio")}"
BOARDS="${BOARDS:-esp32dev esp32-c3-devkitc-02}"
EXAMPLES="${*:-$(ls examples)}"
fail=0

for ex in $EXAMPLES; do
  libs=(--lib=.)
  case "$ex" in
    OnAirSign|KarenMoods)
      if [ -n "${FASTLED_DIR:-}" ]; then libs+=(--lib="$FASTLED_DIR"); else libs+=(--project-option="lib_deps=fastled/FastLED@3.10.10"); fi ;;
    BubbleBusBridge)
      if [ -n "${ASYNC_DIRS:-}" ]; then for d in $ASYNC_DIRS; do libs+=(--lib="$d"); done
      else libs+=(--project-option="lib_deps=https://github.com/ESP32Async/ESPAsyncWebServer.git, https://github.com/ESP32Async/AsyncTCP.git"); fi ;;
  esac
  for board in $BOARDS; do
    printf '%-22s %-24s ' "$ex" "$board"
    if "$PIO" ci "${libs[@]}" --board="$board" "examples/$ex/$ex.ino" >"/tmp/gary-ci-$ex-$board.log" 2>&1; then
      echo ok
    else
      echo FAILED "(see /tmp/gary-ci-$ex-$board.log)"; fail=1
      # Show why, so a CI failure is readable without downloading anything.
      grep -E "error:|Error:|fatal error" "/tmp/gary-ci-$ex-$board.log" | head -8 | sed 's/^/    /' 
    fi
  done
done
exit $fail
