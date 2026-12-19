#!/bin/sh
# Rebuild staged HEX files with Clang/LLD. Run from any directory.
set -eu
HERE=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
ROOT=$(CDPATH= cd -- "$HERE/.." && pwd)
CFG="$ROOT/Inc/config.h"
TMP="$ROOT/Inc/config.h.buildtmp"
cp "$CFG" "$TMP"
restore() { mv "$TMP" "$CFG"; }
trap restore EXIT HUP INT TERM
mkdir -p "$ROOT/HEX_STAGES"
for item in '2:01_OLED_Keypad' '1:02_IR_Drop_Sensor' '3:03_Servo_PWM' '4:04_Sonar_DHT11' '5:05_Buzzer_LED' '0:06_Full_DripGuard'; do
  mode=${item%%:*}; name=${item#*:}
  sed "s/^#define TEST_MODE[[:space:]]*[0-9][0-9]*/#define TEST_MODE            $mode/" "$TMP" > "$CFG"
  rm -rf "$HERE/build_clang"
  (cd "$HERE" && sh build_clang.sh)
  cp "$HERE/build_clang/dripguard.hex" "$ROOT/HEX_STAGES/$name.hex"
  cp "$HERE/build_clang/dripguard.bin" "$ROOT/HEX_STAGES/$name.bin"
done
restore
trap - EXIT HUP INT TERM
