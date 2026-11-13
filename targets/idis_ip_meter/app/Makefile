# IDIS bare-metal bring-up image for the V85xxP / stategrid single-phase board.

ROOT := ../../..
CROSS ?= arm-none-eabi-
CC := $(CROSS)gcc
NM := $(CROSS)nm
OBJCOPY := $(CROSS)objcopy
BUILD ?= build

CFLAGS := -std=gnu11 -mcpu=cortex-m0 -mthumb -ffreestanding -Os -g \
	-ffunction-sections -fdata-sections -w -fpermissive
LDFLAGS := -T idis.ld -nostartfiles -Wl,--gc-sections -Wl,-Map=$(BUILD)/idis.map
INCLUDES := \
	-I$(ROOT) \
	-I$(ROOT)/nidavellir/include \
	-I$(ROOT)/nidavellir/include/kernel \
	-I$(ROOT)/domain \
	-I$(ROOT)/components/protocol/dlms/include \
	-I$(ROOT)/infra \
	-I$(ROOT)/infra/memory \
	-I$(ROOT)/infra/boards/stategrid_single_phase \
	-I$(ROOT)/infra/soc/v85xxp/v8500 \
	-I$(ROOT)/infra/soc/v85xxp/v8500/vendor \
	-I$(ROOT)/infra/soc/v85xxp/v8500/vendor/Lib_Driver/inc \
	-I$(ROOT)/infra/third_party/arm/cmsis

APP_SOURCES := main.c startup.c
BOARD_SOURCES := $(ROOT)/infra/boards/stategrid_single_phase/board_io.c
SOC_SOURCES := $(ROOT)/infra/soc/v85xxp/v8500/v8500_for_single.c \
	$(ROOT)/infra/soc/v85xxp/v8500/lib_CodeRAM.c \
	$(ROOT)/infra/soc/v85xxp/v8500/lib_LoadNVR.c \
	$(ROOT)/infra/soc/v85xxp/v8500/lib_cortex.c \
	$(wildcard $(ROOT)/infra/soc/v85xxp/v8500/vendor/Lib_Driver/src/*.c)
IDIS_SOURCES := $(wildcard $(ROOT)/targets/idis_ip_meter/cosem/*.c) \
	$(wildcard $(ROOT)/targets/idis_ip_meter/cosem/classes/*.c) \
	$(wildcard $(ROOT)/targets/idis_ip_meter/mapper_idis/*.c)
DOMAIN_SOURCES := $(shell find $(ROOT)/domain -name '*.c' -not -path '*/legacy/*')
PROTOCOL_SOURCES := $(ROOT)/components/protocol/dlms/src/nd_axdr.c
INFRA_SOURCES := $(ROOT)/infra/memory/byte_store.c
SOURCES := $(APP_SOURCES) $(BOARD_SOURCES) $(SOC_SOURCES) $(IDIS_SOURCES) \
	$(DOMAIN_SOURCES) $(PROTOCOL_SOURCES) $(INFRA_SOURCES)

.PHONY: all size clean
all:
	@mkdir -p $(BUILD)
	@for src in $(SOURCES); do \
		obj=$(BUILD)/$$(echo $$src | sed 's#^$(ROOT)/##; s#/#_#g; s#\.c$$#.o#'); \
		echo "CC $$src"; \
		$(CC) $(CFLAGS) $(INCLUDES) -c $$src -o $$obj || exit 1; \
	done
	@echo "LD $(BUILD)/idis.elf"
	@$(CC) $(CFLAGS) $(BUILD)/*.o $(LDFLAGS) -o $(BUILD)/idis.elf
	@$(OBJCOPY) -O binary $(BUILD)/idis.elf $(BUILD)/idis.bin
	@$(MAKE) --no-print-directory size

size:
	@echo "== idis firmware =="
	@stat -c '  %n  %s bytes' $(BUILD)/idis.elf $(BUILD)/idis.bin
	@$(NM) --print-size --radix=d $(BUILD)/idis.elf | \
		awk '$$3=="T"||$$3=="t"{text+=$$2} \
		     $$3=="R"||$$3=="r"{rodata+=$$2} \
		     $$3=="D"||$$3=="d"{data+=$$2} \
		     $$3=="B"||$$3=="b"{bss+=$$2} \
		     END{printf "  text=%d  rodata=%d  data=%d  bss=%d  total=%d bytes\n", \
		                 text, rodata, data, bss, text+rodata+data+bss}'

clean:
	rm -rf $(BUILD)
