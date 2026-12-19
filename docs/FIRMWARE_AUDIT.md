# Firmware / build-guide audit notes

## Adjustments made in this package

1. Default I2C speed changed from 400 kHz to 100 kHz for conservative first OLED bring-up. It can be changed back to 400 kHz after reliable testing.
2. Added `TEST_MODE 5` for a simple buzzer + on-board LED test. The original firmware had no dedicated buzzer-only test despite listing the buzzer in the hardware.
3. Added ARM EABI `__aeabi_memclr*` / `__aeabi_memcpy*` wrappers to `standalone/libc_min.c`. The test-mode builds can make Clang emit these helpers; without them, the non-full-app staged builds failed to link.
4. Built staged HEX/BIN files for OLED/keypad, IR drop sensor, servo, sonar+DHT11, buzzer+LED, and full application.

## Clarifications / inaccuracies in the AI PDF

- Firmware supports SSD1306/SH1106 graphics OLED. It does not contain a 16×2 character LCD driver, even though the proposal lists that as an alternative.
- Menu C supports manual servo angle adjustment, OPEN/CLOSED endpoint capture, and live flow display. It does not automatically collect the eight-point angle-vs-flow table; record that table manually.
- Sonar is only a coarse collection-jar cross-check, not the primary delivered-volume sensor.
- The project has no watchdog, no independent hardware fail-closed actuator, no air-in-line detector and no certified patient-side safety monitoring. A hobby servo may release the tube on power loss.
- The supplied source README states the code has not yet been tested on real hardware. The staged HEX files were compile-checked here, not physically tested on the user's Blue Pill or modules.
- The guide's FC-51 emitter/receiver modification is a delicate optical/mechanical adaptation. FC-51 modules differ; prove reliable one-drop/one-count operation before permanent assembly.

## Build validation performed here

- Cross-compiled all six staged modes for Cortex-M3 using Clang/LLD.
- Parsed each Intel HEX record and checked every record checksum; all passed.
- This environment does not have Keil µVision installed, so a native Keil build cannot be claimed here. Build locally in µVision using `keil/control_asm_keil.s`, not `Src/control_asm.s`.
