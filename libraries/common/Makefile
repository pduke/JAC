# JAC - JSON Automation Console
# Copyright (c) 2026 Paul Duke
# SPDX-License-Identifier: MIT

CC ?= cc
AR ?= ar
SIZE ?= size
CFLAGS ?= -Os -std=c99 -Wall -Wextra -Werror
SECTION_FLAGS = -ffunction-sections -fdata-sections
TEST_SOURCE = ../../tests/client-tx-test.c

.PHONY: all test size clean
all: libjac.a

jac.o: jac.c jac.h
	$(CC) $(CPPFLAGS) $(CFLAGS) $(SECTION_FLAGS) -c $< -o $@

jac-rx.o: jac-rx.c jac.h
	$(CC) $(CPPFLAGS) $(CFLAGS) $(SECTION_FLAGS) -c $< -o $@

libjac.a: jac.o jac-rx.o
	$(AR) rcs $@ $^

client-tx-test: $(TEST_SOURCE) jac.h libjac.a
	$(CC) $(CPPFLAGS) $(CFLAGS) $(SECTION_FLAGS) -I. $(TEST_SOURCE) libjac.a $(LDFLAGS) -Wl,--gc-sections $(LDLIBS) -o $@

client-rx-test: ../../tests/client-rx-test.c jac.h libjac.a
	$(CC) $(CPPFLAGS) $(CFLAGS) $(SECTION_FLAGS) -I. $< libjac.a $(LDFLAGS) -Wl,--gc-sections $(LDLIBS) -o $@

test: client-tx-test client-rx-test
	./client-tx-test
	./client-rx-test

size: libjac.a
	$(SIZE) jac.o jac-rx.o

clean:
	$(RM) jac.o jac-rx.o libjac.a client-tx-test client-rx-test
