# DripGuard: Closed-Loop IV Drip Rate Regulator — Project Report

| | |
|---|---|
| **Course** | CSE331L — Microprocessor Interfacing & Embedded System Lab |
| **Institution** | Department of Electrical & Computer Engineering, North South University |
| **Section / Group** | 4 / 6 |
| **Lab instructor** | Md. Wardun Islam Noon |
| **Team** | Rijuan Mahmud, Md Redwan Islam, Nazmus Sakib, Nabiha Nahin Chaiti, Anisha Zaman |
| **Report date** | 19 December 2026 |
| **Firmware version** | DripGuard v1.0 (this repository) |

> **Scope:** course prototype, tested with water only, at 5 V or below. It is not a medical device and must never be connected to a person.

Each section marks where its facts come from: **[source]** = checked against the code in this repository, **[sim]** = from the PC simulation, **[bench]** = observed on the hardware, **[plan]** = designed but not yet implemented or measured.

---

## Contents

1. [Abstract](#1-abstract)
2. [Problem statement and objectives](#2-problem-statement-and-objectives)
3. [System architecture](#3-system-architecture)
4. [Hardware](#4-hardware)
5. [Firmware design](#5-firmware-design)
6. [Verification and simulation](#6-verification-and-simulation)
7. [Testing, results and discussion](#7-testing-results-and-discussion)
8. [Safety limitations](#8-safety-limitations)
9. [Conclusion and future work](#9-conclusion-and-future-work)
10. [How to reproduce](#10-how-to-reproduce)

---

## 1. Abstract

DripGuard is a low-cost add-on that holds a gravity-fed IV line at a flow rate set on a keypad, and raises an alarm when the flow stops, runs free, or the bag runs out. An STM32F103C8T6 (Blue Pill) counts drops with an infrared sensor on an external interrupt, time-stamps each drop to 0.1 ms, converts the interval into a flow rate in mL/h, and runs a PI controller written in ARM Thumb-2 assembly. The controller drives an SG90 servo cam that pinches the IV tube. An OLED shows target and measured rate, a buzzer signals alarms, and every drop is logged over UART as CSV.

In a PC simulation that runs the real `control.c` against a model of a gravity line, the controller held 30–300 mL/h within 0.94 % of target (long-run average) and every alarm fired. On the bench, two hardware limits appeared: the IR module in reflective mode does not see clear water drops, and the SG90 cannot fully pinch a PVC IV tube. Both are discussed in Section 7 with their fixes.

## 2. Problem statement and objectives

### 2.1 Problem

Most IV fluids in public and small private hospitals in Bangladesh run on gravity sets controlled by a manual roller clamp. A nurse sets the rate by counting drops for a minute and turning the clamp, but the rate does not stay put:

- **Drift:** as the bag empties the pressure head falls and flow slows; the tube also relaxes under the clamp.
- **Patient movement:** raising or lowering the arm changes the pressure at the cannula.
- **No warning:** a kinked line, a clamp knocked open or an empty bag is noticed only on the next round.
- **Workload:** on a crowded ward each line needs rechecking many times a day.

Electronic infusion pumps solve this but cost roughly BDT 34,500–38,000 each on the local market, and many need proprietary tubing.

### 2.2 Objectives

1. Measure drip flow rate from drop timing, using an interrupt-driven sensor and a hardware timer.
2. Hold the flow at a keypad-set target (e.g. 60, 120, 200 mL/h) within ±5 %, using closed-loop PI control.
3. Raise occlusion (no flow), free-flow and bag-empty alarms.
4. Show live status on an OLED and log every drop to a PC over UART.
5. Store calibration (drop size, servo angles, PI gains) in flash so it survives power-off.
6. Use mixed C and ARM assembly, EXTI, timers, PWM, I2C, UART and GPIO, as required by CSE331.

## 3. System architecture

```mermaid
flowchart LR
    subgraph Inputs
        IR[IR drop sensor] 
        KP[4x4 keypad]
        SON[HC-SR04]
        DHT[DHT11]
    end
    subgraph STM32F103C8T6
        EXTI[EXTI0 ISR<br/>time stamp] --> FLOW[Flow calc<br/>+ moving average]
        FLOW --> PI[PI controller<br/>ARM assembly]
        FLOW --> ALM[Alarm checker]
        PI --> PWM[TIM3 PWM]
        UI[Menu / UI<br/>app.c]
    end
    subgraph Outputs
        SV[SG90 pinch valve]
        OLED[OLED]
        BZ[Buzzer]
        UART[UART CSV log]
    end
    IR --> EXTI
    KP --> UI
    SON --> ALM
    DHT --> UI
    PWM --> SV
    UI --> OLED
    ALM --> BZ
    FLOW --> UART
    SV -. "physical loop: valve opening<br/>changes the next drop interval" .-> IR
```

Fluid runs from the bag through the drip chamber and the servo pinch valve into a collection jar. Every drop is one measurement: the STM32 turns its timing into a flow rate, compares it with the target and moves the valve, so the loop closes on every drop.

## 4. Hardware

### 4.1 Bill of materials

Prices are from Bangladeshi online shops (December 2026) or local estimates; replace with amounts actually paid.

| Item | Role | Supply | Qty | BDT |
|---|---|---|---|---|
| STM32F103C8T6 Blue Pill | MCU, Cortex-M3 72 MHz, 64 KB flash | 3.3 V (on-board regulator) | 1 | 420 |
| ST-LINK V2 | SWD flashing / debugging | USB | 1 | 375 |
| 0.96" SSD1306 OLED (I2C) | Display | 3.3–5 V | 1 | 340 |
| CP2102 USB-UART | Drop log to PC | USB | 1 | 220 |
| DHT11 module | Room temperature / humidity | 3.3–5.5 V | 1 | 178 |
| SG90 micro servo | Pinch valve actuator (~1.8 kg·cm) | 4.8–6 V | 1 | 130 |
| HC-SR04 | Jar-level cross-check | 5 V | 1 | 90 |
| IR module (LM393 comparator) | Drop detection | 3.3–5 V | 1 | 80 |
| 4×4 membrane keypad | Input | passive | 1 | 45 |
| LEDs + 220 Ω | Status | — | set | 20 |
| Active buzzer, 2N2222, 1 kΩ, 470 µF | Alarm driver, servo supply buffer | 5 V | set | 70 |
| Breadboard, jumpers | Wiring | — | set | 250 |
| 5 V USB adapter (≥ 1 A) | Power | — | 1 | 250 |
| Gravity IV set + bag | Drip chamber, tube, fluid source | — | 1 | 130 |
| Stand, base, valve mount | Mechanical rig | — | set | 300 |
| Graduated measuring cylinder | Accuracy reference | — | 1 | 150 |
| Report printing | Submission | — | 1 | 200 |
| **Total** | | | | **3,248** |

### 4.2 Pin map as implemented in firmware v1.0 [source]

| Module | Signal | Pin | Peripheral / mode |
|---|---|---|---|
| IR drop sensor | OUT | PA0 | EXTI0, both edges; idle level learned at boot (`drop_sensor.c`) |
| Keypad | R1–R4 | PA1–PA4 | Push-pull outputs, active row LOW |
| Keypad | C1–C4 | PA5, PA7, PB0, PB1 | Inputs with pull-up, polled (`keypad.c`) |
| SG90 | Signal | PA6 | TIM3 CH1, 1 MHz tick, ARR 19999 → 50 Hz, 500–2400 µs |
| OLED | SCL / SDA | PB6 / PB7 | I2C1, 100 kHz (bit-bang fallback available) |
| HC-SR04 | TRIG / ECHO | PB10 / PB11 | GPIO; echo timed with the DWT cycle counter |
| DHT11 | DATA | PB12 | Single-wire, timed with DWT |
| Buzzer | Driver | PB13 | GPIO → NPN transistor |
| On-board LED | — | PC13 | Active low |
| UART log | TX | PA9 | USART1, 115200 8N1 |
| ST-LINK | SWDIO / SWCLK | PA13 / PA14 | SWD |

The keypad is always polled, never on interrupts, because PB0 shares EXTI line 0 with the drop sensor on PA0.

### 4.3 Revised pin map (course report / proposal) — not yet in firmware [plan]

The revised design moves keypad column 4 to **PB14** so that **PB1** can read the 5 V rail through a 10 kΩ/10 kΩ divider on ADC1 channel 9, adds **green/yellow/red status LEDs on PB8/PB9/PB15**, and uses **TIM4 at 1 MHz** for DHT11 and HC-SR04 timing. To match it, the firmware needs: the keypad column change, an ADC driver, three LED outputs, and (optionally) the TIM4 timing. Until then, **wire to the table in 4.2**, which is what the HEX files in this repository expect.

### 4.4 Power rules

- One regulated 5 V supply (≥ 1 A, 2 A preferred) feeds the Blue Pill and the servo; 470 µF across the servo supply, stripe to GND.
- Never power the servo from the 3.3 V pin. Join all grounds (servo, board, sensors, ST-LINK).
- Leave ST-LINK 3.3 V unconnected while the board is powered from USB/5 V. BOOT0 = 0.
- HC-SR04 ECHO is 5 V: use the 1 kΩ / 2.2 kΩ divider into PB11.

## 5. Firmware design

Bare-metal C with a hand-written register header (`Inc/stm32f103_regs.h`, from RM0008) — no HAL. The moving average and PI controller are in ARM Thumb-2 assembly (`Src/control_asm.s` for GNU tools, `keil/control_asm_keil.s` for Keil; same 58 instructions).

### 5.1 Modules [source]

| File | Purpose |
|---|---|
| `main.c` | Boot, init order, test modes 1–5 |
| `board.c` | 72 MHz clock from the 8 MHz crystal (HSI fallback), SysTick 1 ms, DWT, GPIO helpers, tiny printf |
| `drop_sensor.c` | EXTI0 drop ISR, TIM2 32-bit time stamps, 60 ms blanking, stream detection |
| `control.c` | Flow, PI management, volume, alarms, sonar cross-check, CSV log |
| `control_asm.s` | `ma_update_asm`, `pi_step_asm` |
| `servo.c` | TIM3 PWM and valve-opening → angle mapping |
| `keypad.c` | 4×4 scan with debounce |
| `i2c.c`, `oled.c`, `font5x7.c` | I2C1 master + SSD1306/SH1106 text driver |
| `sensors.c` | HC-SR04 and DHT11 |
| `settings.c` | Calibration in flash page `0x0800FC00` |
| `app.c` | Menus and main loop |
| `uart_log.c` | USART1 output |

### 5.2 Timers and interrupts [source]

| Resource | Setting | Purpose |
|---|---|---|
| EXTI0 (PA0) | Both edges | Drop start/end; ISR only stores time stamps |
| TIM2 | PSC → 10 kHz, ARR 0xFFFF, overflow counter | 32-bit time stamps in 0.1 ms ticks |
| TIM3 CH1 | 1 MHz, ARR 19999 | 50 Hz servo PWM |
| SysTick | 1 ms | `millis()`, scheduling |
| DWT CYCCNT | 72 MHz | µs timing for HC-SR04 and DHT11 |

### 5.3 Flow calculation

With drop volume in nanolitres and the interval in 0.1 ms ticks, the flow in 0.1 mL/h is

```
flow_x10 = drop_nL × 360 / ticks
```

since flow [mL/h] = drop [mL] × 3600 / interval [s]. **Check:** 50 µL (50 000 nL) every 1.5 s (15 000 ticks) → 50 000 × 360 / 15 000 = 1 200 → 120.0 mL/h. The equivalent hand method: 2 400 drops/h ÷ 20 drops/mL = 120 mL/h.

The average of the last 4 intervals (`MA_LEN`) is used for control, which smooths drop-to-drop jitter. When no drop arrives for a while, the displayed flow decays towards an upper bound of one drop per elapsed time, so a stopped line reads near zero instead of freezing at the last value.

**Delivered volume** = counted drops × calibrated drop volume, keeping the nanolitre remainder so rounding does not accumulate.

**Drop calibration example:** 200 drops weigh 10.46 g of water → 10.46 mL / 200 = 52.3 µL per drop (≈ 19.1 drops/mL).

### 5.4 Control law

- Error in permille of target: `e = (target − flow) × 1000 / target`, so the same gains work at 30 and 300 mL/h.
- Output: valve opening 0–1000 ‰, mapped linearly between the calibrated CLOSED and OPEN servo angles.
- Gains in Q10 fixed point (1024 = 1.0): default **Kp = 40, Ki = 20** (`Inc/config.h`).
- **Anti-windup:** output clamping plus conditional integration (the integral is not updated while the output is saturated).
- The PI runs on every new drop interval, and also once per second while no drops arrive, so a valve that is too closed opens up again.
- Start opening 25 % (`PI_START_OPENING`) to avoid a bolus at start.

### 5.5 Alarms as implemented [source]

| Alarm | Condition (`control.c`, `config.h`) | Action |
|---|---|---|
| OCCLUSION | No drop for 4 × the expected interval, at least 15 s; not before 3 drops or 60 s after start | Buzzer; valve **holds** its position, PI frozen |
| FREE FLOW | Valve ≤ 5 % for 10 s and flow > 150 % of target for 5 drops, **or** > 200 % for 5 drops once settled, **or** beam blocked > 400 ms (continuous stream), **or** drops continue while paused | Buzzer; valve closes |
| BAG EMPTY | Counted volume reaches the entered bag volume | Buzzer; valve closes |
| Warnings | Bag < 10 % remaining; sonar and drop-count volume differ by > 30 mL | OLED warning |

Note: the occlusion alarm holds the valve rather than closing it. The course report's merged "NO FLOW" alarm that also closes the valve is a design revision not yet in v1.0.

### 5.6 Test modes

Set `TEST_MODE` in `Inc/config.h`: 0 full app, 1 drop sensor, 2 keypad, 3 servo, 4 sonar + DHT11, 5 buzzer + LED. Prebuilt images are in `HEX_STAGES/`.

### 5.7 UART log format

One CSV line per drop at 115200 baud; lines starting with `#` are events (START, PAUSE, ALARM, …):

```
t_ms,drop,interval_ms,inst_x10,flow_x10,target_x10,opening,angle_x10,delivered_ul,sonar_ml,alarm
```

## 6. Verification and simulation

### 6.1 Build [source]

All six images were rebuilt from this repository with Clang 18.1.3 + ld.lld for Cortex-M3 (`standalone/build_all_modes.sh`). Each Intel HEX file was parsed: every record checksum is valid and the data lies from `0x08000000` upward (test images 9 204 bytes, full application 13 652 bytes; about 1.3 KB of static RAM). SHA-256 sums are in `HEX_STAGES/SHA256SUMS.txt`.

A Keil µVision build was **not** run by us here; follow `keil/README_KEIL.md` and record your own result.

### 6.2 Assembly correctness [sim]

`verification/asm_model.py` models every instruction of `control_asm.s` (32-bit registers and N/Z/C/V flags) and compares it with the C reference on random inputs. Result: **0 mismatches** for both `pi_step_asm` and `ma_update_asm` (`docs/results/asm_model_check.txt`).

### 6.3 Closed-loop simulation [sim]

`verification/sim.c` runs the real `control.c` against a model of a gravity line with tubing creep, a servo dead-band and a bag that can be lowered. Results (`docs/results/sim_summary.txt`):

| Scenario | Target | Long-run average | Error | Alarm |
|---|---|---|---|---|
| Normal + bag lowered at 15 min | 120 | 119.4 | −0.52 % | none ✔ |
| Target change 120 → 200 | 200 | 199.5 | −0.24 % | none ✔ |
| Target change 200 → 60 | 60 | 59.8 | −0.28 % | none ✔ |
| Low rate | 30 | 29.7 | −0.94 % | none ✔ |
| High rate | 300 | 299.1 | −0.30 % | none ✔ |
| Occlusion at 300 s | 120 | — | — | OCCLUSION at 313.8 s ✔ |
| Tube slips out of cam at 300 s | 120 | — | — | FREE FLOW at 300.9 s ✔ |
| 20 mL bag runs empty | 120 | — | — | BAG EMPTY at 609.4 s ✔ |

![Simulated closed-loop response](images/sim_closed_loop_120.png)

*Figure 1. Simulated 30-minute run at 120 mL/h (`docs/results/sim_log.csv`, the firmware's own UART log). (a) Flow per drop (grey) and the 4-drop moving average (blue); shaded band ±5 %. The bag is lowered at 15 min and the loop recovers. (b) PI valve opening. After the first 5 minutes the mean flow was 119.4 mL/h and 98.7 % of averaged readings were within ±5 %.*

The simulation is evidence that the control logic is sound. It is not evidence of real accuracy: the real valve and drop sensor are far less ideal (Section 7).

## 7. Testing, results and discussion

### 7.1 Bench findings so far [bench]

| Test | Result | Cause | Fix |
|---|---|---|---|
| IR module (FC-51/HW-201, LM393) in reflective mode beside the drip chamber | ❌ Does not count drops | Clear water drops reflect too little; the curved chamber wall reflects more | Mount as **break-beam**: emitter and receiver on opposite sides of the chamber, between nozzle and pooled liquid |
| SG90 pinching a PVC IV tube | ❌ Cannot shut the tube | ~1.8 kg·cm torque is too low | Short-throw (2–3 mm) eccentric cam against a rigid anvil; 5–6 cm silicone tube section at the valve; or MG90S / MG996R (check supply current) |

### 7.2 Bench test plan [plan]

Fill in from the demo runs. Measure true flow with the graduated cylinder (or by weighing water, 1 g ≈ 1 mL).

| Test case | Pass criterion | Measured | Pass / fail |
|---|---|---|---|
| 50 drops counted by eye vs firmware (test mode 1) | 50 = 50 | | |
| Set 120 mL/h, wait to settle | Within ±5 % | | |
| Timed runs at 60, 120, 200 mL/h, volume from cylinder | Volume error < 5 % | | |
| Step change 120 → 200 mL/h | Settles without sustained oscillation | | |
| Bag lowered ~20 cm | Returns to within ±5 % | | |
| Tube pinched | OCCLUSION within the 15 s minimum window | | |
| Bag runs dry | OCCLUSION or BAG EMPTY | | |
| Tube pulled out of valve | FREE FLOW alarm | | |
| UART log vs OLED | Values match | | |

### 7.3 Debugging notes [source]

| Problem | Cause | Fix |
|---|---|---|
| Clock setup clashed with Keil startup | Keil's `SystemInit()` had already started the PLL | `board_init()` switches to HSI and stops the PLL before reconfiguring |
| Keypad column clashed with drop interrupt | PB0 shares EXTI line 0 with PA0 | Keypad polled only |
| Staged test builds failed to link with Clang | Compiler emitted `__aeabi_memclr`/`memcpy` | Wrappers added to `standalone/libc_min.c` |
| First OLED bring-up unreliable at 400 kHz | Long breadboard wires | Default I2C changed to 100 kHz |
| Calibration lost after re-flashing | Full-chip erase | Use sector erase so page `0x0800FC00` survives |

### 7.4 Accuracy and latency

- Time-stamp resolution 0.1 ms: at 1.5 s per drop the timing error is < 0.01 %. Drop-size variation is the larger error source, so drop size is calibrated per IV set.
- The ISR only stores time stamps; the PI step runs in the main loop, so the valve moves within one drop interval.
- The HC-SR04 resolves roughly 3 mm; in a 110 mm jar that is about 28 mL, so it is only a coarse cross-check, never the volume measurement.

## 8. Safety limitations

- **Not a medical device.** No watchdog, no independent fail-closed actuator, no air-in-line detector, no certified safety monitoring.
- An SG90 is not normally-closed: on power loss the tube can reopen. Keep the manual roller clamp in place and reachable.
- Once the tube slips out of the cam, nothing stops the flow except the alarm; a real product needs a separate fail-safe clamp.
- A blocked line and an empty bag look the same to a drop sensor.
- Drop size changes with IV set brand, fluid and temperature.

## 9. Conclusion and future work

DripGuard shows that a ~BDT 3,248 STM32 prototype can measure IV drip rate by interrupt, control it with an assembly PI loop, and raise flow alarms. The firmware logic is verified in simulation; the remaining gap to a working regulator is mechanical (valve force and break-beam sensor mounting), plus real bench measurements.

**Next firmware steps:** apply the revised pin map (PB14 keypad column, PB1 ADC supply monitor, three status LEDs), optional TIM4 sensor timing, an independent watchdog, and a closed-valve fail state on occlusion.

**Future work:** stronger valve or peristaltic/stepper clamp; spring-loaded fail-safe clamp; ESP32 telemetry to a ward dashboard; load cell (HX711) for bag weight; RFID/barcode to load the prescribed rate and set's drop size; PCB, enclosure and battery backup; accuracy tests across IV set brands.

## 10. How to reproduce

```sh
# rebuild all staged HEX files (needs clang, ld.lld, llvm-objcopy)
cd standalone && sh build_all_modes.sh

# assembly model and closed-loop simulation
cd ../verification
python3 asm_model.py
gcc -O1 -I../Inc -o sim sim.c ../Src/control.c -lm && ./sim
```

For Keil µVision 5, see `keil/README_KEIL.md`. For wiring, flashing and calibration step by step, see `docs/BEGINNER_GUIDE.md`.
