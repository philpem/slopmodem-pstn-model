CC ?= cc
CFLAGS ?= -std=c99 -O2 -Wall -Wextra -Werror -pedantic
CPPFLAGS ?= -Iinclude
LDLIBS ?= -lm

BUILD := build

.PHONY: all check clean

TESTS := $(BUILD)/t_g711 $(BUILD)/t_loop $(BUILD)/t_profile $(BUILD)/t_chanshim_loss

all: $(TESTS)

vbt-chanshim: $(BUILD)/vbt-chanshim

$(BUILD):
	mkdir -p $@

$(BUILD)/t_g711: tests/t_g711.c src/g711.c include/vbt/g711.h | $(BUILD)
	$(CC) $(CFLAGS) $(CPPFLAGS) -o $@ tests/t_g711.c src/g711.c $(LDLIBS)

$(BUILD)/t_loop: tests/t_loop.c src/loop.c include/vbt/loop.h | $(BUILD)
	$(CC) $(CFLAGS) $(CPPFLAGS) -o $@ tests/t_loop.c src/loop.c $(LDLIBS)

$(BUILD)/t_profile: tests/t_profile.c src/profile.c src/loop.c src/g711.c \
	include/vbt/profile.h include/vbt/loop.h include/vbt/g711.h | $(BUILD)
	$(CC) $(CFLAGS) $(CPPFLAGS) -o $@ tests/t_profile.c src/profile.c src/loop.c src/g711.c $(LDLIBS)

$(BUILD)/t_chanshim_loss: tests/t_chanshim_loss.c tools/vbt_chanshim.c src/profile.c src/loop.c src/g711.c \
	include/vbt/profile.h include/vbt/loop.h include/vbt/g711.h | $(BUILD)
	$(CC) $(CFLAGS) $(CPPFLAGS) -o $@ tests/t_chanshim_loss.c src/profile.c src/loop.c src/g711.c $(LDLIBS)

$(BUILD)/vbt-chanshim: tools/vbt_chanshim.c src/profile.c src/loop.c src/g711.c \
	include/vbt/profile.h include/vbt/loop.h include/vbt/g711.h | $(BUILD)
	$(CC) $(CFLAGS) $(CPPFLAGS) -o $@ tools/vbt_chanshim.c src/profile.c src/loop.c src/g711.c $(LDLIBS)

check: all
	@for test in $(TESTS); do $$test || exit $$?; done

clean:
	rm -rf $(BUILD)
