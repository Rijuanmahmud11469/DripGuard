# Building DripGuard in Keil uVision 5 (MDK, Arm Compiler 6)

Use `keil/control_asm_keil.s` (armasm syntax) in Keil, **not** `Src/control_asm.s` (GNU syntax, for CubeIDE/GCC).
Both files contain the same 58 instructions in the same order.

## 1. Device pack (once)
Pack Installer: search `STM32F103C8`, then install **Keil::STM32F1xx_DFP**.

## 2. New project
1. Make a folder `DripGuard_Keil`. Copy the zip's `Inc`, `Src` and `keil` folders into it.
2. Project > New uVision Project. Save it as `DripGuard_Keil\DripGuard.uvprojx`.
3. Device: STMicroelectronics > STM32F1 Series > STM32F103 > **STM32F103C8**, then OK.
4. Manage Run-Time Environment: tick **CMSIS > CORE** and **Device > Startup**, then OK.
5. In the Project window, rename "Source Group 1" to `App`. Right-click it > Add Existing Files:
   - every `.c` file in `Src\`
   - `keil\control_asm_keil.s`
   - do NOT add `Src\control_asm.s`

## 3. Options for Target (Alt+F7)
| Tab | Setting |
|---|---|
| Target | Xtal = 8.0 MHz. ARM Compiler = *Use default compiler version 6*. Tick **Use MicroLIB** |
| Output | Tick **Create HEX File** |
| C/C++ (AC6) | Include Paths: `.\Inc`. Language C: `gnu11`. Optimization: `-O1` (or `-Os balanced`) |
| Asm | Assembler Option: **armasm (Arm Syntax)** |
| Debug | Use: **ST-Link Debugger**. Settings > Debug: Port **SW**, Max Clock 1.8 MHz. Settings > Flash Download: tick **Reset and Run**; the algorithm list must show *STM32F10x Med-density Flash* |

## 4. Stack size
Open `startup_stm32f10x_md.s` under *Device* in the project tree. In the **Configuration Wizard** tab, set Stack Size = `0x800`.

## 5. Build and flash
- **F7** Build: 0 errors, Code about 14 KB.
- **F8** Download: the board resets and runs.
- Change `TEST_MODE` in `Inc\config.h` (1..4 for bring-up, 0 for the app), then F7 and F8 again.

## If Keil can't flash a cheap Blue Pill
Error "Not a genuine ST Device" or "Cannot connect": the chip or probe is a clone. The firmware still works:
1. Open **STM32 ST-LINK Utility**, then Target > Connect (try "Connect Under Reset" in Target > Settings and hold RESET while connecting).
2. File > Open `Objects\DripGuard.hex`, then Target > **Program & Verify** > Start.
3. Use a sector erase, not a full-chip erase. A full-chip erase wipes your saved calibration in the last flash page.

## Why the clock code turns the PLL off first
Keil's startup calls `SystemInit()` (in `system_stm32f10x.c`), which already sets 72 MHz. `board_init()` then switches to HSI, stops the PLL and sets it up again. PLL settings can't be changed while it runs. The result is the same 72 MHz, and it no longer depends on what ran first.
