CC ?= cc
CFLAGS ?= -std=c99 -O2 -Wall -Wextra -Werror -pedantic
CPPFLAGS ?= -Iinclude
LDLIBS ?= -lm

BUILD := build

.PHONY: all check clean

all: $(BUILD)/t_g711

$(BUILD):
	mkdir -p $@

$(BUILD)/t_g711: tests/t_g711.c src/g711.c include/vbt/g711.h | $(BUILD)
	$(CC) $(CFLAGS) $(CPPFLAGS) -o $@ tests/t_g711.c src/g711.c $(LDLIBS)

check: all
	$(BUILD)/t_g711

clean:
	rm -rf $(BUILD)
