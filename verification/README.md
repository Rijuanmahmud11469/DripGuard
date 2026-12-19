# Verification tools (run on a PC, not on the STM32)

- `asm_model.py`: instruction-by-instruction model of `Src/control_asm.s` compared with the C reference.
  Run with `python3 asm_model.py`; it should print `0` mismatches.
- `sim.c`: runs the real `Src/control.c` against a simulated gravity IV line (tubing creep, servo dead-band,
  bag lowered, occlusion, tube slipping out, empty bag).
  Build with `gcc -O1 -I../Inc -o sim sim.c ../Src/control.c -lm`, then run `./sim`.
  Optional variables: `VERBOSE=1` prints each minute; `KP=40 KI=20` tries other gains; `DB=10` sets the servo dead-band in permille.
Use the output as "simulation before hardware" evidence in your report.
