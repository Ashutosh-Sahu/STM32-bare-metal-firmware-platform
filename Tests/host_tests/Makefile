# Host unit tests: build the hardware-independent modules with the native
# gcc, with AddressSanitizer and UndefinedBehaviorSanitizer enabled.
ROOT   := ../..
CC     := gcc
BIN    := bin/host_tests
CFLAGS := -std=c11 -Wall -Wextra -Werror -Wshadow -g -O1 \
          -fsanitize=address,undefined -fno-omit-frame-pointer \
          -I. -I$(ROOT)/Core -I$(ROOT)/Utils/time_utils -I$(ROOT)/Utils/debounce \
          -I$(ROOT)/Utils/soft_timer -I$(ROOT)/Utils/timer_calc \
          -I$(ROOT)/Utils/uart_baud -I$(ROOT)/Utils/fmt -I$(ROOT)/Utils/ring_buffer -I$(ROOT)/Utils/cli_core -I$(ROOT)/Utils/adc_conv -I$(ROOT)/Application/scheduler

SRCS := test_main.c test_time_utils.c test_debounce.c test_soft_timer.c test_timer_calc.c \
        test_uart_baud.c test_fmt.c test_ring_buffer.c test_cli.c test_adc_conv.c test_scheduler.c \
        $(ROOT)/Utils/debounce/debounce.c $(ROOT)/Utils/soft_timer/soft_timer.c \
        $(ROOT)/Utils/timer_calc/timer_calc.c $(ROOT)/Utils/uart_baud/uart_baud.c \
        $(ROOT)/Utils/fmt/fmt.c $(ROOT)/Utils/ring_buffer/ring_buffer.c \
        $(ROOT)/Utils/cli_core/cli_line.c $(ROOT)/Utils/cli_core/cli_parse.c \
        $(ROOT)/Utils/cli_core/cli_dispatch.c $(ROOT)/Utils/adc_conv/adc_conv.c \
        $(ROOT)/Application/scheduler/scheduler.c

.PHONY: run clean
run: $(BIN)
	@./$(BIN)

HDRS := $(wildcard *.h) $(wildcard $(ROOT)/Utils/*/*.h) $(ROOT)/Core/fw_status.h \
        $(ROOT)/Application/scheduler/scheduler.h

$(BIN): $(SRCS) $(HDRS)
	@mkdir -p bin
	$(CC) $(CFLAGS) $(SRCS) -o $@

clean:
	rm -rf bin
