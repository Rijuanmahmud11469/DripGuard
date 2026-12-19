# DripGuard — Closed-Loop Gravity IV Drip Rate Regulator

**CSE331L · Microprocessor Interfacing & Embedded Systems Lab · North South University · Section 4, Group 6**

DripGuard is a low-cost add-on for a gravity-fed IV set. An **STM32F103C8T6 (Blue Pill)** counts drops with an infrared sensor, time-stamps every drop to 0.1 ms, turns the drop interval into a flow rate in mL/h, and runs a **PI controller written in ARM Thumb-2 assembly** that drives an **SG90 servo pinch valve** on the tube. An OLED shows target and actual flow, a keypad sets the target, and the firmware raises **occlusion, free-flow and bag-empty alarms**.

> ⚠️ **Water-only lab prototype. Not a medical device.** Never connect it to a person or use it to regulate a real infusion. A hobby servo is not a fail-safe clamp: on power loss the tube can reopen.

📄 **Full technical report:** [`docs/PROJECT_REPORT.md`](docs/PROJECT_REPORT.md)
🧰 **Beginner wiring + flashing guide:** [`docs/BEGINNER_GUIDE.md`](docs/BEGINNER_GUIDE.md)
🛠️ **Keil µVision 5 build steps:** [`keil/README_KEIL.md`](keil/README_KEIL.md)

---

## How it works

```mermaid
flowchart LR
    BAG[IV bag<br/>water] --> CH[Drip chamber]
    CH -->|drop breaks IR beam| IR[IR drop sensor]
    IR -->|EXTI0 on PA0| MCU
    KP[4x4 keypad] -->|GPIO scan| MCU
    SON[HC-SR04<br/>jar level] -->|PB10/PB11| MCU
    DHT[DHT11] -->|PB12| MCU
    subgraph MCU[STM32F103C8T6 @ 72 MHz]
        T2[TIM2 0.1 ms time stamps] --> MA[4-drop moving average<br/>ma_update_asm]
        MA --> PI[PI controller<br/>pi_step_asm]
        PI --> ALM[Alarm checks]
    end
    MCU -->|TIM3 CH1 PWM 50 Hz, PA6| SV[SG90 pinch valve]
    MCU -->|I2C1 PB6/PB7| OLED[SSD1306 OLED]
    MCU -->|PB13| BZ[Buzzer]
    MCU -->|USART1 PA9| PC[PC CSV log]
    CH --> SV -->|tube| JAR[Collection jar]
    SV -.->|valve opening changes next drop interval| CH
```

1. Each falling drop interrupts the IR beam → **EXTI0** interrupt on PA0.
2. **TIM2** (10 kHz + software overflow counter) gives a 32-bit time stamp in 0.1 ms ticks.
3. Flow in 0.1 mL/h: `flow_x10 = drop_volume_nL × 360 / interval_ticks`
   (50 µL every 1.5 s → 50 000 × 360 / 15 000 = 1 200 → **120.0 mL/h**).
4. The last 4 intervals are averaged in assembly (`ma_update_asm`).
5. The PI step in assembly (`pi_step_asm`, Q10 gains, anti-windup) outputs a valve opening 0–1000 ‰.
6. **TIM3 CH1** PWM (50 Hz, 500–2400 µs) moves the SG90 cam between the calibrated OPEN and CLOSED angles.
7. Delivered volume = counted drops × calibrated drop volume; the HC-SR04 is only a coarse cross-check.

## Results so far

| Check | How | Result |
|---|---|---|
| Firmware build | Clang 18.1.3 + LLD, Cortex-M3 (`standalone/build_all_modes.sh`) | All 6 images build; full app 13 652 bytes flash, valid Intel HEX at `0x08000000` |
| Assembly correctness | `verification/asm_model.py`: instruction model vs C reference, random inputs | **0 mismatches** (PI and moving average) |
| Closed loop (simulation) | Real `control.c` against a simulated gravity line ([`verification/sim.c`](verification/sim.c)) | 30, 60, 120, 200, 300 mL/h held within **0.94 %** (long-run average error) |
| Alarms (simulation) | Occlusion, tube slips out, bag empty | All three fired; no false alarms in the normal runs |
| Hardware bench tests | Reflective IR module, SG90 on PVC tube | ❌ Reflective mode misses clear drops; ❌ SG90 cannot fully pinch PVC tube (fixes in the report) |

![Simulated closed-loop response at 120 mL/h](docs/images/sim_closed_loop_120.png)

*Simulated 30-minute run at a 120 mL/h target (data: [`docs/results/sim_log.csv`](docs/results/sim_log.csv)). (a) Flow per drop (grey) and the firmware's 4-drop average (blue); the shaded band is ±5 %. At 15 min the bag is lowered, and the PI loop recovers. (b) Valve opening from the PI controller. After the first 5 min the mean flow was 119.4 mL/h and 98.7 % of averaged readings were inside ±5 %.*

Full simulation output: [`docs/results/sim_summary.txt`](docs/results/sim_summary.txt). **Not yet measured on the real rig** — see the bench-test table in the report.

## Repository layout

| Path | Contents |
|---|---|
| `Inc/config.h` | Every setting you might change: `TEST_MODE`, OLED type, servo angles, PI gains, alarm limits |
| `Src/` | Bare-metal C drivers and application (no HAL): `main.c`, `app.c`, `control.c`, `drop_sensor.c`, `servo.c`, `keypad.c`, `i2c.c`, `oled.c`, `sensors.c`, `settings.c`, `uart_log.c`, `board.c` |
| `Src/control_asm.s` | ARM assembly PI + moving average, **GNU syntax** (GCC / Clang / CubeIDE) |
| `keil/control_asm_keil.s` | The same routines in **armasm syntax** for Keil µVision 5 |
| `HEX_STAGES/` | Ready-to-flash staged test images (`01`…`06`), with SHA-256 checksums |
| `standalone/` | Startup file, linker script, Makefile and Clang build scripts (no IDE needed) |
| `verification/` | PC-side assembly model and closed-loop simulator |
| `docs/` | Project report, beginner guide, firmware audit notes, results and figures |

## Quick start

### 1. Flash a staged test image (no build needed)

Flash in order, and **power off before changing any wires**:

| Order | File | Connect | Pass when |
|---|---|---|---|
| 1 | `01_OLED_Keypad.hex` | OLED + keypad | All 16 keys show correctly |
| 2 | `02_IR_Drop_Sensor.hex` | + IR sensor | 50 real drops = 50 counts |
| 3 | `03_Servo_PWM.hex` | + SG90 on a separate 5 V supply, no tube | Smooth movement, no resets |
| 4 | `04_Sonar_DHT11.hex` | + HC-SR04 (ECHO via divider) + DHT11 | Sensible distance and room reading |
| 5 | `05_Buzzer_LED.hex` | + NPN buzzer driver | Beep and LED blink |
| 6 | `06_Full_DripGuard.hex` | Everything | Menu works; calibrate before a water run |

Use **STM32CubeProgrammer** (or legacy ST-LINK Utility): ST-LINK SWDIO → PA13, SWCLK → PA14, GND → GND, BOOT0 = 0. Use sector erase, not full-chip erase, so the calibration page at `0x0800FC00` survives.

### 2. Build it yourself

- **Keil µVision 5:** follow [`keil/README_KEIL.md`](keil/README_KEIL.md). Add `keil/control_asm_keil.s`, **not** `Src/control_asm.s`. Change `TEST_MODE` in `Inc/config.h` (0 = full app, 1–5 = test modes) and press F7.
- **Clang / LLD (Linux, macOS, WSL):** `cd standalone && sh build_all_modes.sh` rebuilds every file in `HEX_STAGES/`.
- **GNU Arm toolchain:** `cd standalone && make`.

### 3. Run the PC-side checks

```sh
cd verification
python3 asm_model.py                                     # expect 0 mismatches
gcc -O1 -I../Inc -o sim sim.c ../Src/control.c -lm && ./sim
```

## Pin map (firmware v1.0, as implemented)

| Peripheral | STM32 pin | Notes |
|---|---|---|
| IR drop sensor OUT | PA0 | EXTI0, both edges, idle level learned at boot |
| Keypad rows R1–R4 | PA1, PA2, PA3, PA4 | Outputs |
| Keypad columns C1–C4 | PA5, PA7, PB0, PB1 | Inputs, pull-up, polled |
| SG90 signal | PA6 | TIM3 CH1, 50 Hz |
| OLED SCL / SDA | PB6 / PB7 | I2C1, 100 kHz, address 0x3C (SSD1306 or SH1106) |
| HC-SR04 TRIG / ECHO | PB10 / PB11 | ECHO through a 1 kΩ / 2.2 kΩ divider |
| DHT11 DATA | PB12 | 10 kΩ pull-up if bare sensor |
| Buzzer | PB13 | Through an NPN transistor |
| On-board LED | PC13 | Active low |
| UART TX (log) | PA9 | 115200 8N1 |
| SWDIO / SWCLK | PA13 / PA14 | ST-LINK |

The course report describes a revised pin map (keypad C4 on PB14, 5 V monitor on PB1, three status LEDs, TIM4 sensor timing). **That revision is not in this firmware yet** — see Section 4.3 of the report.

## Keypad controls (full application)

- **Menu:** `A` start infusion · `B` drop calibration · `C` servo calibration · `D` PI gains
- **Number entry:** digits · `*` backspace · `#` OK · `D` back
- **Running:** `*` pause (clamp closes) · `#` resume / acknowledge alarm · `A` new target · `C` mute 60 s · `D` stop

## Team

Rijuan Mahmud · Md Redwan Islam · Nazmus Sakib · Nabiha Nahin Chaiti · Anisha Zaman
Lab instructor: Md. Wardun Islam Noon

## Status and honesty notes

- Built and verified in simulation; **not yet validated on hardware end-to-end**.
- The HEX files here were built with Clang/LLD from exactly the sources in this repository. A Keil build has not been run by us in CI; build it locally and check for 0 errors.
- Known hardware issues and their fixes are documented in [`docs/PROJECT_REPORT.md`](docs/PROJECT_REPORT.md#7-testing-results-and-discussion).
