# JAC - JSON Automation Console
# File: Makefile | Description: Native Linux client build and tests
# Copyright (c) 2026 Paul Duke
# SPDX-License-Identifier: MIT
CC ?= cc
AR ?= ar
CFLAGS ?= -Os -std=c99 -Wall -Wextra -Werror
CPPFLAGS += -D_POSIX_C_SOURCE=200809L -I. -I../common
SECTION_FLAGS = -ffunction-sections -fdata-sections
# Keep native and cross-compiled objects separate.
TARGET = native
PI_ZERO_TOOLCHAIN ?= $(HOME)/toolchains/cross-pi-gcc-12.2.0-0
ifeq ($(TARGET),native)
  BUILD := .build/native
else ifeq ($(TARGET),arm64)
  BUILD := .build/arm64
  CC := aarch64-linux-gnu-gcc
  AR := aarch64-linux-gnu-ar
  ARM64_SYSROOT ?= $(HOME)/Toolchains/arm64-bookworm
  ARCH_FLAGS := --sysroot=$(ARM64_SYSROOT)
else ifeq ($(TARGET),pi-zero)
  BUILD := .build/pi-zero
  CC := $(PI_ZERO_TOOLCHAIN)/bin/arm-linux-gnueabihf-gcc
  AR := $(PI_ZERO_TOOLCHAIN)/bin/arm-linux-gnueabihf-ar
  ARCH_FLAGS := -mcpu=arm1176jzf-s -mfpu=vfp -mfloat-abi=hard
else
  $(error Unknown TARGET '$(TARGET)'; use native, arm64 or pi-zero)
endif
COMPACT ?= 1
ifeq ($(COMPACT),1)
BUILD := $(BUILD)-compact
CPPFLAGS += -DJAC_CLIENT_COMPACT=1
endif
COMMON := jac-client-tx jac-client-rx jac-client-strings
OBJECTS := $(addprefix $(BUILD)/,$(addsuffix .o,$(COMMON))) $(BUILD)/jac-serial.o $(BUILD)/jac-tcp.o $(BUILD)/jac-connection.o $(BUILD)/jac-bluetooth.o $(BUILD)/jac-spp.o
HEADERS := $(wildcard ../common/*.h) jac-serial.h jac-tcp.h jac-linux-stream.h jac-connection.h jac-bluetooth.h jac-rfcomm-socket.h jac-spp.h
LIB := $(BUILD)/libjacclient.a
DEMO := $(BUILD)/LibrarySmokeTest
.PHONY: all test clean
all: $(LIB) $(DEMO) $(BUILD)/jac-spp-helper.py
$(BUILD)/jac-spp-helper.py: jac-spp-helper.py | $(BUILD)
	cp $< $@
$(BUILD):
	mkdir -p $@
$(BUILD)/jac-client-%.o: ../common/jac-client-%.c $(HEADERS) Makefile | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(ARCH_FLAGS) $(SECTION_FLAGS) -c $< -o $@
$(BUILD)/jac-%.o: jac-%.c $(HEADERS) Makefile | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(ARCH_FLAGS) $(SECTION_FLAGS) -c $< -o $@
$(LIB): $(OBJECTS)
	$(AR) rcs $@ $^
$(DEMO): examples/LibrarySmokeTest/main.c $(HEADERS) $(LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(ARCH_FLAGS) $(SECTION_FLAGS) $< $(LIB) $(LDFLAGS) -Wl,--gc-sections $(LDLIBS) -o $@
$(BUILD)/serial-test: tests/serial-test.c $(HEADERS) $(LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(ARCH_FLAGS) $< $(LIB) $(LDFLAGS) -lutil $(LDLIBS) -o $@
$(BUILD)/stream-buffer-test: tests/stream-buffer-test.c $(HEADERS) $(LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(ARCH_FLAGS) $< $(LIB) $(LDFLAGS) $(LDLIBS) -o $@
ifeq ($(TARGET),native)
ifeq ($(COMPACT),1)
test: $(DEMO)
	$(MAKE) -C ../common COMPACT=1 test
	python3 tests/tcp-test.py $(DEMO) Compact
	$(MAKE) COMPACT=0 test
else
test: $(BUILD)/serial-test $(BUILD)/stream-buffer-test $(DEMO)
	$(MAKE) -C ../common COMPACT=0 test
	$(BUILD)/serial-test
	$(BUILD)/stream-buffer-test
	python3 tests/demo-test.py $(DEMO)
	python3 tests/tcp-test.py $(DEMO)
	python3 tests/spp-ipc-test.py $(DEMO)
endif
else
test:
	@echo "Cross-built executables must be tested on the target Pi; use make TARGET=native test for host tests." >&2
	@exit 1
endif
clean:
	$(RM) -r $(BUILD)

.PHONY: deb deb-arm64 deb-armv6
deb:
	bash packaging/build-deb.sh

deb-arm64:
	bash packaging/build-deb.sh arm64

deb-armv6:
	bash packaging/build-deb.sh armhf

# Standalone portable source archive (no Git checkout required).
.PHONY: dist-source
dist-source:
	bash ../../packaging/build-source.sh client
