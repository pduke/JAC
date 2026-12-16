# JAC - JSON Automation Console
#
# File:        Makefile
# Description: Build and clean targets for the Linux GTK console.
#
# Author:      Paul Duke
# Created:     2026-11-30
# Project:     https://github.com/pduke/JAC
# License:     MIT
#
# SPDX-License-Identifier: MIT

CC = gcc
PKG_CONFIG ?= pkg-config
CFLAGS = -Wall -Wextra -O2 $(shell $(PKG_CONFIG) --cflags gtk4 libcjson)
LDLIBS = $(shell $(PKG_CONFIG) --libs gtk4 libcjson)
# Optional X11 placement support; Wayland restores size/state only.
ifneq ($(shell $(PKG_CONFIG) --exists x11 && echo yes),)
CFLAGS += -DJAC_HAVE_X11 $(shell $(PKG_CONFIG) --cflags x11)
LDLIBS += $(shell $(PKG_CONFIG) --libs x11)
endif
# Preserve ./jac as the public launch command; intermediate files live in .build.
TARGET = jac
BUILD = .build
OBJECTS = $(addprefix $(BUILD)/,main.o diagnostics.o protocol.o application.o configuration.o communications.o serial-baud.o)
all: $(TARGET)
$(TARGET): $(OBJECTS)
	mkdir -p $(dir $@)
	$(CC) $(LDFLAGS) -o $@ $^ $(LDLIBS)
$(BUILD):
	mkdir -p $@
$(BUILD)/%.o: %.c | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) -MMD -MP -c $< -o $@
-include $(OBJECTS:.o=.d)
clean:
	rm -rf $(BUILD)
	rm -f $(TARGET) *.o
.PHONY: all clean

# Debian packages: native or ARM64 cross-build.
deb:
	bash packaging/build-deb.sh
deb-arm64:
	bash packaging/build-deb.sh arm64
.PHONY: deb deb-arm64

# Standalone portable source archive (no Git checkout required).
.PHONY: dist-source
dist-source:
	bash ../../packaging/build-source.sh console

# GTK-independent compact wire codec test (uses the console's cJSON dependency).
.PHONY: test-compact
test-compact: | $(BUILD)
	$(CC) -std=c99 -Wall -Wextra -Werror $(shell $(PKG_CONFIG) --cflags libcjson) ../../tests/linux-compact-test.c protocol.c $(shell $(PKG_CONFIG) --libs libcjson) -o $(BUILD)/compact-test
	$(BUILD)/compact-test
