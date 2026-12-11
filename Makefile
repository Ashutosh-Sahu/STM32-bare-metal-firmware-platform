# =============================================================================
#  STM32 Bare-Metal Firmware Platform - NUCLEO-F030R8 (STM32F030R8, Cortex-M0)
#
#  make            Build firmware  -> build/firmware.elf / .bin / .hex / .map
#  make size       Print Flash / RAM usage
#  make test       Build and run host unit tests (native gcc)
#  make clean      Remove build output
#
#  Toolchain: GNU Arm Embedded (arm-none-eabi-gcc). Override with
#  `make PREFIX=/path/to/arm-none-eabi-` if it is not on PATH.
# =============================================================================

PREFIX  ?= arm-none-eabi-
CC      := $(PREFIX)gcc
OBJCOPY := $(PREFIX)objcopy
SIZE    := $(PREFIX)size

TARGET   := firmware
BUILD    := build
LDSCRIPT := Core/linker/STM32F030R8_FLASH.ld

# ---- Sources ---------------------------------------------------------------
C_SRCS := \
    Core/main.c \
    Core/system_init.c \
    Drivers/rcc/rcc.c \
    Drivers/gpio/gpio.c

ASM_SRCS := Core/startup/startup_stm32f030x8.s

INCLUDES := \
    -ICore \
    -IDrivers/rcc \
    -IDrivers/gpio \
    -IVendor/CMSIS/Core/Include \
    -IVendor/CMSIS/Device/ST/STM32F0xx/Include

# ---- Flags -----------------------------------------------------------------
CPU      := -mcpu=cortex-m0 -mthumb -mfloat-abi=soft
DEFINES  := -DSTM32F030x8
WARNINGS := -Wall -Wextra -Werror -Wshadow -Wstrict-prototypes -Wmissing-prototypes

CFLAGS  := $(CPU) $(DEFINES) $(INCLUDES) -std=c11 -Os -g3 \
           -ffunction-sections -fdata-sections -fno-common $(WARNINGS) -MMD -MP
ASFLAGS := $(CPU) -x assembler-with-cpp
LDFLAGS := $(CPU) -T$(LDSCRIPT) --specs=nano.specs -nostartfiles \
           -Wl,--gc-sections -Wl,-Map=$(BUILD)/$(TARGET).map -Wl,--print-memory-usage \
           -Wl,--no-warn-rwx-segments

OBJS := $(addprefix $(BUILD)/,$(C_SRCS:.c=.o)) $(addprefix $(BUILD)/,$(ASM_SRCS:.s=.o))
DEPS := $(OBJS:.o=.d)

# ---- Targets ---------------------------------------------------------------
.PHONY: all size clean test

all: $(BUILD)/$(TARGET).elf $(BUILD)/$(TARGET).bin $(BUILD)/$(TARGET).hex size

$(BUILD)/%.o: %.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/%.o: %.s
	@mkdir -p $(dir $@)
	$(CC) $(ASFLAGS) -c $< -o $@

$(BUILD)/$(TARGET).elf: $(OBJS) $(LDSCRIPT)
	$(CC) $(OBJS) $(LDFLAGS) -o $@

$(BUILD)/$(TARGET).bin: $(BUILD)/$(TARGET).elf
	$(OBJCOPY) -O binary $< $@

$(BUILD)/$(TARGET).hex: $(BUILD)/$(TARGET).elf
	$(OBJCOPY) -O ihex $< $@

size: $(BUILD)/$(TARGET).elf
	$(SIZE) --format=berkeley $<

# Host unit tests (added from the Day 3 milestone onwards).
test:
	@if [ -f Tests/host_tests/Makefile ]; then \
	    $(MAKE) --no-print-directory -C Tests/host_tests; \
	else echo "No host tests yet (first suite arrives with the Day 3 milestone)."; fi

clean:
	rm -rf $(BUILD)

-include $(DEPS)
