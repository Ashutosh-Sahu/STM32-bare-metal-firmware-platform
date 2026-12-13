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
    Core/version.c \
    Core/system_init.c \
    Core/fault.c \
    Drivers/rcc/rcc.c \
    Drivers/gpio/gpio.c \
    Drivers/systick/systick.c \
    Drivers/exti/exti.c \
    Drivers/timer/timer_periodic.c \
    Drivers/usart/usart.c \
    Drivers/adc/adc.c \
    Drivers/pwm/pwm.c \
    Drivers/power/power.c \
    Drivers/iwdg/iwdg.c \
    Application/button/button.c \
    Application/console/console.c \
    Application/led_control/led_control.c \
    Application/cli/cli.c \
    Application/analog/analog.c \
    Application/pwm_control/pwm_control.c \
    Application/scheduler/scheduler.c \
    Application/app_tasks/app_tasks.c \
    Application/system_monitor/system_monitor.c \
    Utils/debounce/debounce.c \
    Utils/soft_timer/soft_timer.c \
    Utils/timer_calc/timer_calc.c \
    Utils/uart_baud/uart_baud.c \
    Utils/fmt/fmt.c \
    Utils/ring_buffer/ring_buffer.c \
    Utils/cli_core/cli_line.c \
    Utils/cli_core/cli_parse.c \
    Utils/cli_core/cli_dispatch.c \
    Utils/adc_conv/adc_conv.c

ASM_SRCS := Core/startup/startup_stm32f030x8.s

INCLUDES := \
    -ICore \
    -IDrivers/rcc \
    -IDrivers/gpio \
    -IDrivers/systick \
    -IDrivers/exti \
    -IDrivers/timer \
    -IDrivers/usart \
    -IDrivers/adc \
    -IDrivers/pwm \
    -IDrivers/power \
    -IDrivers/iwdg \
    -IApplication/button \
    -IApplication/console \
    -IApplication/led_control \
    -IApplication/cli \
    -IApplication/analog \
    -IApplication/pwm_control \
    -IApplication/scheduler \
    -IApplication/app_tasks \
    -IApplication/system_monitor \
    -IUtils/time_utils \
    -IUtils/debounce \
    -IUtils/soft_timer \
    -IUtils/timer_calc \
    -IUtils/uart_baud \
    -IUtils/fmt \
    -IUtils/ring_buffer \
    -IUtils/cli_core \
    -IUtils/adc_conv \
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
.PHONY: all size clean test FORCE

all: $(BUILD)/$(TARGET).elf $(BUILD)/$(TARGET).bin $(BUILD)/$(TARGET).hex size

# Set V=1 to see full compiler command lines.
V ?= 0
ifeq ($(V),0)
Q := @
endif

$(BUILD)/%.o: %.c
	@mkdir -p $(dir $@)
	@echo "  CC    $<"
	$(Q)$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/%.o: %.s
	@mkdir -p $(dir $@)
	@echo "  AS    $<"
	$(Q)$(CC) $(ASFLAGS) -c $< -o $@

$(BUILD)/$(TARGET).elf: $(OBJS) $(LDSCRIPT)
	@echo "  LD    $@"
	$(Q)$(CC) $(OBJS) $(LDFLAGS) -o $@

$(BUILD)/$(TARGET).bin: $(BUILD)/$(TARGET).elf
	$(OBJCOPY) -O binary $< $@

$(BUILD)/$(TARGET).hex: $(BUILD)/$(TARGET).elf
	$(OBJCOPY) -O ihex $< $@

size: $(BUILD)/$(TARGET).elf
	$(SIZE) --format=berkeley $<

# Host unit tests: pure-C modules compiled with the native gcc.
test:
	@if [ -f Tests/host_tests/Makefile ]; then \
	    $(MAKE) --no-print-directory -C Tests/host_tests; \
	else echo "No host tests found."; fi

clean:
	rm -rf $(BUILD)

# Always recompile the build stamp so 'version' shows the real build time.
$(BUILD)/Core/version.o: FORCE
FORCE:

-include $(DEPS)
