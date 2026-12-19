#!/bin/sh
# Alternative build with clang + ld.lld (no GNU Arm toolchain needed).
set -e
mkdir -p build_clang
CF="--target=thumbv7m-none-eabi -mcpu=cortex-m3 -mthumb -mfloat-abi=soft -Os -g -Wall -Wextra \
    -ffunction-sections -fdata-sections -ffreestanding -fno-builtin -I../Inc"
for f in ../Src/*.c libc_min.c; do clang $CF -c "$f" -o build_clang/$(basename "$f" .c).o; done
for f in ../Src/control_asm.s startup_stm32f103c8.s; do clang $CF -c "$f" -o build_clang/$(basename "$f" .s).o; done
ld.lld -T stm32f103c8.ld --gc-sections -Map=build_clang/dripguard.map build_clang/*.o -o build_clang/dripguard.elf
llvm-objcopy -O binary build_clang/dripguard.elf build_clang/dripguard.bin
llvm-objcopy -O ihex build_clang/dripguard.elf build_clang/dripguard.hex
llvm-size build_clang/dripguard.elf 2>/dev/null || ls -l build_clang/dripguard.bin
