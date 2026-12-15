# JAC - JSON Automation Console
# Copyright (c) 2026 Paul Duke
# SPDX-License-Identifier: MIT

CC ?= cc
AR ?= ar
SIZE ?= size
CFLAGS ?= -Os -std=c99 -Wall -Wextra -Werror
SECTION_FLAGS = -ffunction-sections -fdata-sections

COMPACT ?= 0
BUILD := .build
ifeq ($(COMPACT),1)
BUILD := .build/compact
CPPFLAGS += -DJAC_CLIENT_COMPACT=1
endif
LIB := $(BUILD)/libjacclient.a
OBJECTS := $(BUILD)/jac-client-tx.o $(BUILD)/jac-client-rx.o $(BUILD)/jac-client-strings.o

.PHONY: all test size clean
all: $(LIB)

$(BUILD):
	mkdir -p $@

$(BUILD)/%.o: %.c jac-client.h jac-client-values.h jac-client-strings.h jac-client-keywords.h | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(SECTION_FLAGS) -c $< -o $@

$(LIB): $(OBJECTS)
	$(AR) rcs $@ $^

$(BUILD)/client-%-test: ../../tests/client-%-test.c jac-client.h jac-client-values.h $(LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(SECTION_FLAGS) -I. $< $(LIB) $(LDFLAGS) -Wl,--gc-sections $(LDLIBS) -o $@

ifeq ($(COMPACT),1)
test: $(BUILD)/client-compact-test
	$(BUILD)/client-compact-test
else
test: $(BUILD)/client-tx-test $(BUILD)/client-rx-test $(BUILD)/client-values-test
	$(BUILD)/client-tx-test
	$(BUILD)/client-rx-test
	$(BUILD)/client-values-test
endif

size: $(LIB)
	$(SIZE) $(OBJECTS)

clean:
	$(RM) -r $(BUILD)
	$(RM) jac.o jac-rx.o libjac.a client-tx-test client-rx-test
