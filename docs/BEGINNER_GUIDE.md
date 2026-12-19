# DripGuard — beginner build package (STM32F103C8T6 Blue Pill)

**Educational prototype for water only. Not a medical device. Never connect it to a patient or a real IV line.**

## Included files

- `Inc/`, `Src/`: bare-metal firmware (register-level C + ARM assembly).
- `keil/control_asm_keil.s`: Keil assembler version. Do not add `Src/control_asm.s` to Keil.
- `HEX_STAGES/`: ready-to-flash staged Intel HEX and BIN files.
- `standalone/`: Clang/LLD build support.
- `keil/README_KEIL.md`: original Keil setup instructions.

The supplied HEX files were cross-compiled with Clang/LLD for Cortex-M3 using the included standalone startup. You can flash them for staged testing. You can also build the sources in Keil with the Keil-specific assembly file.

## How it works

1. IR sensor detects a drop crossing the beam.
2. PA0 EXTI0 interrupt records its timestamp using TIM2.
3. The main loop calculates the time between drops and converts it to mL/hour.
4. A moving average of four intervals smooths the reading.
5. A PI controller compares measured flow with the target.
6. TIM3 PWM on PA6 moves the SG90 pinch cam to open or squeeze the tube.
7. OLED displays target, actual flow, delivered/remaining volume and warnings.
8. HC-SR04 is only a secondary jar-volume cross-check; DHT11 is informational.

## Calculations in simple words

TIM2 runs at 10,000 ticks/second, so one tick is 0.1 ms.

- `ticks = current_drop_timestamp - previous_drop_timestamp`
- `flow_x10 = drop_volume_nL * 360 / ticks`
- `flow_mL_per_hour = flow_x10 / 10`

Example: 50,000 nL/drop and 15,000 ticks (1.5 seconds):
`50,000 × 360 / 15,000 = 1,200`, which means 120.0 mL/hour.

Volume estimate: `counted drops × calibrated volume per drop`. The firmware retains the fractional nanolitre remainder to reduce rounding loss.

PI controller: if measured flow is below target, it increases valve opening; if above target, it decreases opening. The assembly routines implement moving average and PI arithmetic. Anti-windup limits the integral term.

## Pin connections

All grounds must be common. Never feed 5 V into an STM32 pin unless it is confirmed 5-V tolerant. The HC-SR04 ECHO pin uses a divider in this wiring plan.

| Module | Module pin | Blue Pill | Notes |
|---|---|---|---|
| IR drop sensor comparator | OUT | PA0 | Power module at 3.3 V; tune potentiometer. |
| SG90 servo | Signal/orange | PA6 | TIM3 CH1, 50 Hz. Red to external 5 V; brown/black to GND. |
| SSD1306 OLED | SCL | PB6 | I2C1, 3.3 V. |
| SSD1306 OLED | SDA | PB7 | I2C1, 3.3 V, address 0x3C. Firmware supports SSD1306/SH1106 graphics OLED, not a 16×2 character LCD. |
| 4×4 keypad | R1–R4 | PA1, PA2, PA3, PA4 | Verify ribbon pin order. |
| 4×4 keypad | C1–C4 | PA5, PA7, PB0, PB1 | Eight matrix wires; no VCC. |
| HC-SR04 | TRIG | PB10 | VCC = 5 V. |
| HC-SR04 | ECHO | PB11 | Use divider: ECHO → 1 kΩ → PB11; PB11 → 2.2 kΩ → GND. |
| DHT11 | DATA | PB12 | 3.3 V; bare 4-pin sensor needs 10 kΩ pull-up to 3.3 V. |
| Active buzzer | NPN driver input | PB13 | PB13 → 1 kΩ → NPN base; emitter GND; collector buzzer −; buzzer + 5 V. |
| On-board LED | — | PC13 | Active-low. |
| USB-TTL (optional) | Adapter RX | PA9 | 3.3 V logic, 115200 8N1; connect GND; do not connect adapter VCC. |
| ST-LINK V2 | SWDIO | PA13 | Connect SWDIO, SWCLK, GND. |
| ST-LINK V2 | SWCLK | PA14 | Leave ST-LINK 3.3 V disconnected when board is externally powered. |

### Power rules

- Use a regulated 5 V supply rated for at least 2 A.
- Feed servo 5 V directly from the 5 V supply rail, not from ST-LINK 3.3 V or the Blue Pill 3.3 V pin.
- Power the Blue Pill through micro-USB 5 V or a regulated 5 V input, not both simultaneously.
- Join servo supply GND, Blue Pill GND, sensor GND and ST-LINK GND.
- Place a 470 µF electrolytic capacitor across servo 5 V/GND close to the servo. Stripe is negative/GND; observe polarity.
- Do not connect ST-LINK 3.3 V while USB/external 5 V is powering the board.
- BOOT0 = 0 for normal operation.

## Staged tests — flash in this order

Disconnect power before changing wiring. Keep the IV tube and cam disconnected during the first servo test.

| Order | HEX file | Connect | Pass condition |
|---|---|---|---|
| 1 | `01_OLED_Keypad.hex` | OLED + keypad | OLED test screen; all 16 keys report correctly. |
| 2 | `02_IR_Drop_Sensor.hex` | Add IR sensor | 50 real drops = 50 counts; no doubles/misses. |
| 3 | `03_Servo_PWM.hex` | Add SG90 and external 5 V | Smooth movement; no reset; no mechanical load. |
| 4 | `04_Sonar_DHT11.hex` | Add HC-SR04 + DHT11 | Distance changes sensibly; DHT11 gives room reading. |
| 5 | `05_Buzzer_LED.hex` | Add NPN buzzer driver | Beep and LED blink once per second. |
| 6 | `06_Full_DripGuard.hex` | All individually tested parts | Menu works; proceed to calibration before a water run. |

Matching `.bin` files are included, but use `.hex` with STM32CubeProgrammer or ST-LINK Utility.

## Keil µVision 5 setup

1. In Pack Installer, install `Keil::STM32F1xx_DFP` (STM32F1 device support): <https://www.keil.arm.com/packs/stm32f1xx_dfp-keil/>.
2. Extract this folder to a short path such as `C:\DripGuard`.
3. Project → New µVision Project. Select `STMicroelectronics → STM32F1 Series → STM32F103 → STM32F103C8`.
4. If offered, select CMSIS CORE and Device Startup in Run-Time Environment.
5. Add every `.c` file in `Src/` to the source group.
6. Add `keil\control_asm_keil.s`.
7. Do **not** add `Src\control_asm.s`; it uses GNU assembler syntax.
8. Options for Target: Xtal 8.0 MHz; Arm Compiler 6; C/C++ include path set to the extracted `Inc` folder; Output → `Create HEX File`; Debug → ST-Link Debugger, Port SW, conservative SWD clock around 1–2 MHz.
9. Press F7. The HEX is created in the project's `Objects` folder.
10. To build another test HEX in Keil, edit `TEST_MODE` in `Inc/config.h`, press F7, and copy/rename the HEX before changing the mode again.

Modes: 0 full app; 1 IR; 2 OLED/keypad; 3 servo; 4 sonar+DHT11; 5 buzzer+LED.

**Keil caveat:** Keil is not installed in this build environment, so I cannot claim a local µVision build was tested. The included HEX files were compiled with Clang/LLD for Cortex-M3. Follow the Keil steps above for a local build and verify it reports zero errors.

## Flashing

STMicroelectronics has discontinued the legacy STM32 ST-LINK Utility; STM32CubeProgrammer is its replacement. Download from <https://www.st.com/en/development-tools/stm32cubeprog.html>.

1. ST-LINK SWDIO → PA13; SWCLK → PA14; GND → GND.
2. Leave ST-LINK 3.3 V disconnected if the board has USB/external power.
3. Open STM32CubeProgrammer; select ST-LINK; Connect.
4. Open the selected `.hex` file and press Download/Program. Enable verification if offered.
5. Reset the board.
6. If connection fails: confirm BOOT0=0, check SWD wires, lower SWD frequency, or try Connect Under Reset while holding RESET.

If you already have legacy ST-LINK Utility installed, Target → Program & Verify can be used. Avoid full-chip erase if you need to retain calibration stored in the final flash page.

## Mechanical water-test setup

- Use water only. Secure the bottle about 80 cm above the collection jar.
- Keep the drip chamber vertical and fluid level below the IR beam.
- Prime tubing and remove visible air bubbles.
- Keep the outlet above the water surface in the collection jar.
- Mount HC-SR04 above the centre of a wide, straight-sided jar, pointing down.
- Tube must pass straight through pinch-cam guides. Keep manual roller clamp reachable.
- Do not leave tubing pinched for days; it can deform permanently.

## Calibration before full run

1. IR sensor: TEST_MODE 1. Adjust potentiometer until one falling drop produces one count. Verify 50 drops by eye = 50 counts.
2. Servo endpoints: full app → menu C. Find the fully open angle and the angle where flow stops. Do not force servo against an end stop or let it buzz/stall. Save endpoints with `#`.
3. Drop volume: menu B. Count 200 drops into a weighed cup. For water, 1 g ≈ 1 mL. Repeat three times if using a 1 g kitchen scale. Enter measured volume in 0.01 mL units as the screen requests and save.
4. Angle-versus-flow table: menu C lets you move the servo manually and displays live flow; it does not automatically create the eight-row table described in the PDF. Record eight angle/flow readings by hand, waiting for flow to settle at each angle.
5. Start with a modest water-test target. Observe flow and collected volume. Tune PI gains only after the mechanics and drop calibration are stable.
6. Weigh collected water to measure true flow. Do not claim ±5% unless the scale benchmark proves it.

## Keypad controls in full app

- Menu: A start; B drop-size calibration; C servo calibration; D PI gains.
- Number entry: digits; `*` backspace; `#` confirm; D back.
- Start: enter target rate in whole mL/h, bag volume in mL, then choose 1 = 20 drops/mL, 2 = 60 drops/mL, 3 = calibrated drop size.
- Running: `*` pause/close; `#` resume or acknowledge alarm; A change target; C mute briefly; D stop.

## Known limitations / warnings

- FC-51 modules vary in polarity, threshold and optical geometry. A reflective obstacle module is not automatically a reliable through-beam drop detector. The emitter/receiver extension described in the source guide is delicate; test it before permanent mounting.
- HC-SR04 readings from narrow jars or rippled water are noisy; use only as a secondary cross-check.
- DHT11 is not required for core flow control and can be left disconnected during early tests.
- SG90 + foam-board cam is not a precision medical actuator. Tubing, cam geometry, bottle height and tubing creep affect flow.
- On power loss or servo failure, the tube may reopen. Keep the manual roller clamp available.
- No watchdog, independent flow sensor, air-in-line detector, patient-side occlusion detection or medical safety certification is implemented.
