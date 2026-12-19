# Standalone build with the GNU Arm toolchain (arm-none-eabi-gcc).
# STM32CubeIDE users do NOT need this file.
#
#   make            -> build/dripguard.elf, .bin, .hex
#   make flash      -> program with st-flash (stlink tools)
#   make CC=clang   -> also works with clang + ld.lld (see build_clang.sh)

PREFIX ?= arm-none-eabi-
CC      = $(PREFIX)gcc
OBJCOPY = $(PREFIX)objcopy
SIZE    = $(PREFIX)size

SRC  = $(wildcard ../Src/*.c) libc_min.c
ASM  = ../Src/control_asm.s startup_stm32f103c8.s
OUT  = build

CFLAGS  = -mcpu=cortex-m3 -mthumb -Os -g -Wall -Wextra -ffunction-sections -fdata-sections \
          -ffreestanding -fno-builtin -I../Inc
LDFLAGS = -mcpu=cortex-m3 -mthumb -nostdlib -T stm32f103c8.ld -Wl,--gc-sections -Wl,-Map=$(OUT)/dripguard.map

OBJ = $(patsubst %.c,$(OUT)/%.o,$(notdir $(SRC))) $(patsubst %.s,$(OUT)/%.o,$(notdir $(ASM)))
vpath %.c ../Src .
vpath %.s ../Src .

all: $(OUT)/dripguard.bin

$(OUT):
	mkdir -p $(OUT)

$(OUT)/%.o: %.c | $(OUT)
	$(CC) $(CFLAGS) -c $< -o $@

$(OUT)/%.o: %.s | $(OUT)
	$(CC) $(CFLAGS) -c $< -o $@

$(OUT)/dripguard.elf: $(OBJ)
	$(CC) $(LDFLAGS) $(OBJ) -lgcc -o $@
	$(SIZE) $@

$(OUT)/dripguard.bin: $(OUT)/dripguard.elf
	$(OBJCOPY) -O binary $< $@
	$(OBJCOPY) -O ihex $< $(OUT)/dripguard.hex

flash: $(OUT)/dripguard.bin
	st-flash write $< 0x08000000

clean:
	rm -rf $(OUT)

.PHONY: all flash clean
