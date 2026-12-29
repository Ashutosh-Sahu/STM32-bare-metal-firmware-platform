# Host unit tests: the modules without hardware access, built with the PC's
# gcc. AddressSanitizer and UndefinedBehaviorSanitizer catch memory errors
# and undefined behaviour (e.g. signed overflow) while the tests run.
ROOT   := ../..
CC     := gcc
BIN    := bin/host_tests
CFLAGS := -std=c11 -Wall -Wextra -Werror -Wshadow -g -O1 \
          -fsanitize=address,undefined -fno-omit-frame-pointer \
          -I. -I$(ROOT)/Core -I$(ROOT)/Utils/ring_buffer -I$(ROOT)/Utils/debounce \
          -I$(ROOT)/Utils/cli_parser -I$(ROOT)/Application/scheduler

SRCS := test_main.c test_ring_buffer.c test_debounce.c test_cli.c test_scheduler.c \
        $(ROOT)/Utils/ring_buffer/ring_buffer.c $(ROOT)/Utils/debounce/debounce.c \
        $(ROOT)/Utils/cli_parser/cli_parser.c $(ROOT)/Application/scheduler/scheduler.c

HDRS := $(wildcard *.h) $(wildcard $(ROOT)/Utils/*/*.h) $(ROOT)/Core/fw_status.h \
        $(ROOT)/Application/scheduler/scheduler.h

.PHONY: run clean
run: $(BIN)
	@./$(BIN)

$(BIN): $(SRCS) $(HDRS)
	@mkdir -p bin
	$(CC) $(CFLAGS) $(SRCS) -o $@

clean:
	rm -rf bin
