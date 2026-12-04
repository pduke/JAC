# JAC - JSON Automation Console
# Copyright (c) 2026 Paul Duke
# SPDX-License-Identifier: MIT

CC ?= cc
AR ?= ar
SIZE ?= size
CFLAGS ?= -Os -std=c99 -Wall -Wextra -Werror
SECTION_FLAGS = -ffunction-sections -fdata-sections

BUILD := .build
LIB := $(BUILD)/libjacclient.a
OBJECTS := $(BUILD)/jac-client-tx.o $(BUILD)/jac-client-rx.o

.PHONY: all test size clean
all: $(LIB)

$(BUILD):
	mkdir -p $@

$(BUILD)/%.o: %.c jac-client.h | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(SECTION_FLAGS) -c $< -o $@

$(LIB): $(OBJECTS)
	$(AR) rcs $@ $^

$(BUILD)/client-%-test: ../../tests/client-%-test.c jac-client.h $(LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(SECTION_FLAGS) -I. $< $(LIB) $(LDFLAGS) -Wl,--gc-sections $(LDLIBS) -o $@

test: $(BUILD)/client-tx-test $(BUILD)/client-rx-test
	$(BUILD)/client-tx-test
	$(BUILD)/client-rx-test

size: $(LIB)
	$(SIZE) $(OBJECTS)

clean:
	$(RM) -r $(BUILD)
	$(RM) jac.o jac-rx.o libjac.a client-tx-test client-rx-test
