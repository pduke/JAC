# JAC - JSON Automation Console
# File: Makefile | Description: Native Linux client build and tests
# Copyright (c) 2026 Paul Duke
# SPDX-License-Identifier: MIT
CC ?= cc
AR ?= ar
CFLAGS ?= -Os -std=c99 -Wall -Wextra -Werror
CPPFLAGS += -D_POSIX_C_SOURCE=200809L -I. -I../common
SECTION_FLAGS = -ffunction-sections -fdata-sections
BUILD := .build
COMMON := jac-client-tx jac-client-rx jac-client-strings
OBJECTS := $(addprefix $(BUILD)/,$(addsuffix .o,$(COMMON))) $(BUILD)/jac-serial.o
HEADERS := $(wildcard ../common/*.h) jac-serial.h
LIB := $(BUILD)/libjacclient.a
DEMO := $(BUILD)/LibrarySmokeTest
.PHONY: all test clean
all: $(LIB) $(DEMO)
$(BUILD):
	mkdir -p $@
$(BUILD)/jac-client-%.o: ../common/jac-client-%.c $(HEADERS) | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(SECTION_FLAGS) -c $< -o $@
$(BUILD)/jac-serial.o: jac-serial.c $(HEADERS) | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(SECTION_FLAGS) -c $< -o $@
$(LIB): $(OBJECTS)
	$(AR) rcs $@ $^
$(DEMO): examples/LibrarySmokeTest/main.c $(HEADERS) $(LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(SECTION_FLAGS) $< $(LIB) $(LDFLAGS) -Wl,--gc-sections $(LDLIBS) -o $@
$(BUILD)/serial-test: tests/serial-test.c $(HEADERS) $(LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(LIB) $(LDFLAGS) -lutil $(LDLIBS) -o $@
test: $(BUILD)/serial-test $(DEMO)
	$(MAKE) -C ../common test
	$(BUILD)/serial-test
	python3 tests/demo-test.py $(DEMO)
clean:
	$(RM) -r $(BUILD)
