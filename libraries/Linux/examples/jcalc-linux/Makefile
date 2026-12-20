# JAC - JSON Automation Console
# File: Makefile | Description: Build against the installed Linux client library.
# Author: Paul Duke | SPDX-License-Identifier: MIT
CC ?= cc
PKG_CONFIG ?= pkg-config
CFLAGS ?= -O2 -std=c99 -Wall -Wextra -Werror
CPPFLAGS += -D_POSIX_C_SOURCE=200809L
.PHONY: all test clean
all: jcalc-linux
jcalc-linux: main.c calculator.c platform.c calculator.h platform.h benchmark-pi.h Makefile
	$(PKG_CONFIG) --exists jac-client
	$(CC) $(CPPFLAGS) $(CFLAGS) $$($(PKG_CONFIG) --cflags jac-client) main.c calculator.c platform.c $(LDFLAGS) $$($(PKG_CONFIG) --libs jac-client) -lm $(LDLIBS) -o $@
calculator-test: test.c calculator.c calculator.h benchmark-pi.h Makefile
	$(CC) $(CPPFLAGS) $(CFLAGS) test.c calculator.c $(LDFLAGS) -lm $(LDLIBS) -o $@
test: calculator-test
	./calculator-test
clean:
	$(RM) jcalc-linux calculator-test

.PHONY: test-tcp
test-tcp: jcalc-linux
	python3 tcp-test.py ./jcalc-linux "$$($(PKG_CONFIG) --variable=json_mode jac-client)" "$$($(PKG_CONFIG) --variable=includedir jac-client)/jac-client-keywords.h"
