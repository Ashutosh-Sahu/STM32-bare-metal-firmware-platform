# Host unit tests: build the hardware-independent modules with the native
# gcc, with AddressSanitizer and UndefinedBehaviorSanitizer enabled.
ROOT   := ../..
CC     := gcc
BIN    := bin/host_tests
CFLAGS := -std=c11 -Wall -Wextra -Werror -Wshadow -g -O1 \
          -fsanitize=address,undefined -fno-omit-frame-pointer \
          -I. -I$(ROOT)/Core -I$(ROOT)/Utils/time_utils -I$(ROOT)/Utils/debounce \
          -I$(ROOT)/Utils/soft_timer -I$(ROOT)/Utils/timer_calc

SRCS := test_main.c test_time_utils.c test_debounce.c test_soft_timer.c test_timer_calc.c \
        $(ROOT)/Utils/debounce/debounce.c $(ROOT)/Utils/soft_timer/soft_timer.c \
        $(ROOT)/Utils/timer_calc/timer_calc.c

.PHONY: run clean
run: $(BIN)
	@./$(BIN)

HDRS := $(wildcard *.h) $(wildcard $(ROOT)/Utils/*/*.h) $(ROOT)/Core/fw_status.h

$(BIN): $(SRCS) $(HDRS)
	@mkdir -p bin
	$(CC) $(CFLAGS) $(SRCS) -o $@

clean:
	rm -rf bin
