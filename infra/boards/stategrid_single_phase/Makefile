# Host-independent cross build for the stategrid single-phase board package.
# The board is legacy code; this target proves it compiles with the ARM GCC
# toolchain and reports the artifact size after every build.

ROOT := ../../..
CROSS ?= arm-none-eabi-
CC := $(CROSS)gcc
LD := $(CROSS)ld
NM := $(CROSS)nm
BUILD ?= build

CFLAGS := -std=gnu11 -mcpu=cortex-m0 -mthumb -ffreestanding -Os -g -w -fpermissive
INCLUDES := \
	-I$(ROOT) \
	-I$(ROOT)/nidavellir/include \
	-I$(ROOT)/nidavellir/include/kernel \
	-I$(ROOT)/targets/stategrid_meter \
	-I$(ROOT)/infra/boards/stategrid_single_phase \
	-I$(ROOT)/infra/soc/v85xxp/v8500 \
	-I$(ROOT)/infra/third_party/arm/cmsis \
	-I$(ROOT)/infra/soc/v85xxp/v8500/vendor \
	-I$(ROOT)/infra/soc/v85xxp/v8500/vendor/Lib_Driver/inc \
	-I$(ROOT)/infra/kernel \
	-I$(ROOT)/infra/memory \
	-I$(ROOT)/domain \
	-I$(ROOT)/application \
	-I$(ROOT)/application/adapters/dl698

SOURCES := \
	eeprom.c esam698_v2.c iic_driver.c ndv_Norflash.c ndv_RN8209.c relay.c \
	board_io.c iic_pins.c spi_pins.c uart_pins.c rn8209_pins.c esam_pins.c \
	relay_pins.c spi_driver.c uart_driver.c
OBJS := $(SOURCES:%.c=$(BUILD)/%.o)

.PHONY: all size clean
all: $(BUILD)/board.elf size

$(BUILD)/%.o: %.c | $(BUILD)
	$(CC) $(CFLAGS) $(INCLUDES) -c $< -o $@

$(BUILD)/board.elf: $(OBJS)
	$(LD) -r -o $@ $(OBJS)

size: $(BUILD)/board.elf
	@echo "== board artifacts =="
	@stat -c '  %n  %s bytes' $(BUILD)/board.elf
	@for o in $(OBJS); do stat -c '  %n  %s bytes' $$o; done
	@$(NM) --print-size --radix=d $(BUILD)/board.elf | \
		awk '$$3=="T"||$$3=="t"{text+=$$2} \
		     $$3=="R"||$$3=="r"{rodata+=$$2} \
		     $$3=="D"||$$3=="d"{data+=$$2} \
		     $$3=="B"||$$3=="b"{bss+=$$2} \
		     END{printf "  text=%d  rodata=%d  data=%d  bss=%d  total=%d bytes\n", \
		                 text, rodata, data, bss, text+rodata+data+bss}'

$(BUILD):
	mkdir -p $(BUILD)

clean:
	rm -rf $(BUILD)
