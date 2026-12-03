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
TARGET = jac
all: $(TARGET)
$(TARGET): main.o diagnostics.o protocol.o application.o configuration.o communications.o
	$(CC) $(LDFLAGS) -o $@ $^ $(LDLIBS)
main.o diagnostics.o application.o: diagnostics.h
main.o application.o: application.h
protocol.o application.o: protocol.h
diagnostics.o: test-cases.h
main.o configuration.o: configuration.h application.h diagnostics.h
configuration.o communications.o: communications.h
clean:
	rm -f $(TARGET) *.o
.PHONY: all clean
