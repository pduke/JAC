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
CFLAGS = -Wall -Wextra -O2 $(shell pkg-config --cflags gtk4 libcjson)
LDLIBS = $(shell pkg-config --libs gtk4 libcjson)
# Optional X11 placement support; Wayland restores size/state only.
ifneq ($(shell pkg-config --exists x11 && echo yes),)
CFLAGS += -DJAC_HAVE_X11 $(shell pkg-config --cflags x11)
LDLIBS += $(shell pkg-config --libs x11)
endif
# Preserve ./jac as the public launch command; intermediate files live in .build.
TARGET = jac
BUILD = .build
OBJECTS = $(addprefix $(BUILD)/,main.o diagnostics.o protocol.o application.o configuration.o communications.o)
all: $(TARGET)
$(TARGET): $(OBJECTS)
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

# Native Debian package (not a cross-build).
deb:
	bash packaging/build-deb.sh
.PHONY: deb
