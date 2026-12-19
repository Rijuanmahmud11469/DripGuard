# DripGuard firmware (STM32F103C8T6, bare-metal C + ARM assembly)

Closed-loop gravity IV infusion regulator for CSE331. Lab prototype, tested with water only, not a medical device.

## What's in the folder

| Path | What it is |
|---|---|
| `Inc/config.h` | **Every setting you change**: test mode, servo angles, PI gains, alarm limits, jar size |
| `Inc/stm32f103_regs.h` | Register map from RM0008. No HAL and no CMSIS needed |
| `Src/main.c` | Boot, init order, bring-up test modes 1-4 |
| `Src/app.c` | OLED/keypad user interface and main loop |
| `Src/control.c` | Flow calculation, PI loop, volume, alarms, sonar cross-check |
| `Src/control_asm.s` | **ARM assembly**: `ma_update_asm` (moving average), `pi_step_asm` (PI with anti-windup) |
| `Src/drop_sensor.c` | EXTI0 drop interrupt + TIM2 32-bit time stamps (0.1 ms) |
| `Src/servo.c` | TIM3 CH1 PWM 50 Hz on PA6, valve-opening mapping |
| `Src/i2c.c`, `Src/oled.c`, `Src/font5x7.c` | I2C1 master (hardware or bit-bang) + SSD1306/SH1106 text driver |
| `Src/keypad.c` | 4x4 keypad scan with debounce |
| `Src/sensors.c` | HC-SR04 sonar and DHT11 with DWT microsecond timing |
| `Src/uart_log.c` | USART1 CSV log, 115200 baud on PA9 |
| `Src/settings.c` | Saves calibration to the last flash page (survives power-off) |
| `Src/board.c` | 72 MHz clock, SysTick 1 ms, DWT, GPIO helpers, tiny printf |
| `keil/` | **Keil uVision 5**: `control_asm_keil.s` (armasm syntax) + `README_KEIL.md` setup steps |
| `standalone/` | Makefile, startup file and linker script for building **without** an IDE |

## Build in Keil uVision 5

See `keil/README_KEIL.md`.

## Build in STM32CubeIDE (alternative)

1. File > New > STM32 Project. In the MCU selector type **STM32F103C8**, choose **STM32F103C8Tx**, then Next.
2. Name it `DripGuard`. Set Language **C**, Binary **Executable**, Project Type **Empty**, then Finish.
3. In Project Explorer, **delete** the generated `Src/main.c`.
4. Drag every file from this `Inc/` folder into the project's `Inc/`, and every file from `Src/` into the project's `Src/`. Choose "Copy files". Do **not** copy `standalone/`.
5. Project > Build Project. The result should be 0 errors and about 14 KB of flash.
6. Wire the ST-LINK: SWDIO to DIO, SWCLK to DCLK, GND to GND. Then Run > Debug As > STM32 C/C++ Application > OK > Resume (F8).

If the ST-LINK won't connect, see "Troubleshooting" in the build guide. The usual fixes are "connect under reset" and the clone-chip ID fix.

## Build without CubeIDE

```
cd standalone
make            # needs arm-none-eabi-gcc;  output build/dripguard.bin
make flash      # needs st-flash
./build_clang.sh  # alternative with clang + ld.lld
```

## Test modes (set `TEST_MODE` in `Inc/config.h`, rebuild, flash)

| Mode | Shows | Keys |
|---|---|---|
| 1 | Drop count, interval, flow at 20 drops/mL, pulse width, live pin level | `#` resets count |
| 2 | Last 20 keys pressed | any |
| 3 | Servo angle and pulse width, live flow | `2`/`8` = +/-1 deg, `3`/`9` = +/-5 deg, `0` = 90 deg, `*` = sweep |
| 4 | Sonar distance, DHT11 temperature/humidity, error counts | none |
| 0 | Full application | see below |

## Keypad (application)

- **Menu:** `A` start infusion, `B` drop calibration, `C` servo calibration, `D` PI gains.
- **Number entry:** digits; `*` backspace; `#` OK; `D` back.
- **Running:** `*` pause (clamp closes); `#` resume, or acknowledge an alarm; `A` new target rate; `C` mute for 60 s; `D` stop.
- **Drop calibration:** `1`/`2` = 100/200 drops; `3`/`9` = valve more/less open; `#` start. At N drops the clamp closes automatically. Enter the measured volume in 0.01 mL (5.23 mL is typed `523`), then `#` to save.
- **Servo calibration:** `2`/`8` = +/-1 deg, `3`/`9` = +/-5 deg, `1`/`7` = +/-0.2 deg. `A` stores the current angle as OPEN, `B` as CLOSED, `#` saves to flash.

## UART CSV log (one line per drop)

```
t_ms,drop,interval_ms,inst_x10,flow_x10,target_x10,opening,angle_x10,delivered_ul,sonar_ml,alarm
```

Lines that start with `#` are events (START, PAUSE, ALARM, TARGET...). Capture them with PuTTY "session logging" or the Arduino serial monitor, then open the file in Excel.

## Verification done before hand-over

- Cross-compiled for Cortex-M3 (clang 18 + ld.lld): 13.6 KB flash, 1.4 KB RAM, no warnings. The vector table and assembly encodings were checked by disassembly.
- `control_asm.s` was modelled instruction by instruction and matched the C reference on 100,000 random PI steps and 90,000 moving-average updates.
- `control.c` was run in a host simulation of a gravity line with tubing creep, servo dead-band and a 30 cm bag drop. It held 30, 60, 120, 200 and 300 mL/h within 1.3 % (long-run average). Occlusion, free-flow and bag-empty alarms all fired, with no false alarms in normal runs.
- **Not yet tested on real hardware.** Run test modes 1-4 first.
