# Host unit tests: build the hardware-independent modules with the native
# gcc, with AddressSanitizer and UndefinedBehaviorSanitizer enabled.
ROOT   := ../..
CC     := gcc
BIN    := bin/host_tests
CFLAGS := -std=c11 -Wall -Wextra -Werror -Wshadow -g -O1 \
          -fsanitize=address,undefined -fno-omit-frame-pointer \
          -I. -I$(ROOT)/Utils/time_utils -I$(ROOT)/Utils/debounce

SRCS := test_main.c test_time_utils.c test_debounce.c \
        $(ROOT)/Utils/debounce/debounce.c

.PHONY: run clean
run: $(BIN)
	@./$(BIN)

HDRS := $(wildcard *.h) $(wildcard $(ROOT)/Utils/*/*.h)

$(BIN): $(SRCS) $(HDRS)
	@mkdir -p bin
	$(CC) $(CFLAGS) $(SRCS) -o $@

clean:
	rm -rf bin
