# JAC - JSON Automation Console
# File: Makefile
# Description: Native AVR library and smoke test build.
# Author: Paul Duke
# Created: 2026-12-04
# SPDX-License-Identifier: MIT
EXAMPLE ?= jsmoke-avr
LTO ?= 0
COMPACT ?= 0
STACK_CHECK ?= $(if $(filter jcalc-avr,$(EXAMPLE)),1,0)
MCU ?= atmega328p
F_CPU ?= 16000000UL
BAUD ?= 115200
JAC_UART_RX_SIZE ?= 64
JAC_RX_SIZE ?= 64
AVR_CC ?= avr-gcc
AVR_AR ?= avr-ar
AVR_OBJCOPY ?= avr-objcopy
AVR_SIZE ?= avr-size
AVR_NM ?= avr-nm
NM ?= nm
AVRDUDE ?= avrdude
PROGRAMMER ?= arduino
UPLOAD_BAUD ?= 57600
PORT ?=
COMMON := ../common
DOWNLOADS := $(abspath ../../downloads)
PACKAGE := $(DOWNLOADS)/JACClient-AVR.zip
STAGE := $(CURDIR)/.build/package/JACClient-AVR
BUILD := .build/$(MCU)-$(F_CPU)-$(BAUD)-$(JAC_UART_RX_SIZE)-$(JAC_RX_SIZE)
CPPFLAGS += -I. -I$(COMMON) -DF_CPU=$(F_CPU) -DBAUD=$(BAUD) -DJAC_UART_RX_SIZE=$(JAC_UART_RX_SIZE) -DJAC_RX_SIZE=$(JAC_RX_SIZE)
CFLAGS := -mmcu=$(MCU) -Os -std=gnu99 -Wall -Wextra -Werror -ffunction-sections -fdata-sections
ifeq ($(LTO),1)
BUILD := $(BUILD)-lto
CFLAGS += -flto
ifeq ($(origin AVR_AR),file)
AVR_AR := avr-gcc-ar
endif
endif
ifeq ($(STACK_CHECK),1)
BUILD := $(BUILD)-stack
CPPFLAGS += -DCALC_STACK_CHECK
endif
ifeq ($(COMPACT),1)
BUILD := $(BUILD)-compact
CPPFLAGS += -DJAC_CLIENT_COMPACT=1
endif
LIB := $(BUILD)/libjacclient.a
ELF := $(BUILD)/$(EXAMPLE).elf
HEX := $(BUILD)/$(EXAMPLE).hex
APP_OBJECTS := $(BUILD)/$(EXAMPLE)-main.o
ifeq ($(EXAMPLE),jcalc-avr)
APP_OBJECTS += $(BUILD)/calculator.o
endif
ifeq ($(EXAMPLE),jlog-avr)
APP_OBJECTS += $(BUILD)/TWI.o $(BUILD)/clock-core.o $(BUILD)/display-spi.o $(BUILD)/external-log.o
endif
.PHONY: all library size upload clean test test-compact check-strings package calculator-test twi-driver test-twi test-jlog
all: $(HEX)
library: $(LIB) $(BUILD)/jac-uart.o
twi-driver: $(BUILD)/TWI.o
$(BUILD)/TWI.o: TWI.c TWI.h | $(BUILD)
	$(AVR_CC) $(CPPFLAGS) $(CFLAGS) -c $< -o $@
$(BUILD):
	mkdir -p $@
$(BUILD)/jac-client-%.o: $(COMMON)/jac-client-%.c $(COMMON)/jac-client.h $(COMMON)/jac-client-values.h $(COMMON)/jac-client-strings.h $(COMMON)/jac-client-keywords.h | $(BUILD)
	$(AVR_CC) $(CPPFLAGS) $(CFLAGS) -c $< -o $@
$(LIB): $(BUILD)/jac-client-tx.o $(BUILD)/jac-client-rx.o $(BUILD)/jac-client-strings.o
	$(AVR_AR) rcs $@ $^
$(BUILD)/jac-uart.o: jac-uart.c jac-uart.h $(COMMON)/jac-client.h $(COMMON)/jac-client-values.h $(COMMON)/jac-client-strings.h $(COMMON)/jac-client-keywords.h | $(BUILD)
	$(AVR_CC) $(CPPFLAGS) $(CFLAGS) -c $< -o $@
$(BUILD)/$(EXAMPLE)-main.o: examples/$(EXAMPLE)/main.c jac-uart.h $(COMMON)/jac-client.h $(COMMON)/jac-client-values.h $(COMMON)/jac-client-strings.h $(COMMON)/jac-client-keywords.h | $(BUILD)
	$(AVR_CC) $(CPPFLAGS) $(CFLAGS) -c $< -o $@
$(BUILD)/jlog-avr-main.o: TWI.h examples/jlog-avr/clock-core.h examples/jlog-avr/display-spi.h examples/jlog-avr/external-log.h
$(BUILD)/display-spi.o: examples/jlog-avr/display-spi.c examples/jlog-avr/display-spi.h examples/jlog-avr/clock-core.h | $(BUILD)
	$(AVR_CC) $(CPPFLAGS) $(CFLAGS) -c $< -o $@
$(BUILD)/external-log.o: examples/jlog-avr/external-log.c examples/jlog-avr/external-log.h TWI.h | $(BUILD)
	$(AVR_CC) $(CPPFLAGS) $(CFLAGS) -c $< -o $@
$(BUILD)/clock-core.o: examples/jlog-avr/clock-core.c examples/jlog-avr/clock-core.h | $(BUILD)
	$(AVR_CC) $(CPPFLAGS) $(CFLAGS) -c $< -o $@
$(BUILD)/jcalc-avr-main.o: examples/jcalc-avr/calculator.h examples/jcalc-avr/benchmark-pi.h
$(BUILD)/calculator.o: examples/jcalc-avr/calculator.c examples/jcalc-avr/calculator.h | $(BUILD)
	$(AVR_CC) $(CPPFLAGS) $(CFLAGS) -c $< -o $@
$(ELF): $(APP_OBJECTS) $(BUILD)/jac-uart.o $(LIB)
	$(AVR_CC) $(CFLAGS) -Wl,--gc-sections $^ -lm -o $@
$(HEX): $(ELF)
	$(AVR_OBJCOPY) -O ihex -R .eeprom $< $@
size: $(ELF)
	$(AVR_SIZE) -C --mcu=$(MCU) $(ELF)
ifneq ($(LTO),1)
	$(AVR_SIZE) $(BUILD)/jac-client-tx.o $(BUILD)/jac-client-rx.o $(BUILD)/jac-client-strings.o $(BUILD)/jac-uart.o $(APP_OBJECTS)
endif
check-strings: $(ELF)
	sh tests/check-strings.sh $(AVR_NM) $(ELF) $(COMPACT)
upload: $(HEX)
	@test -n "$(PORT)" || { echo 'Specify PORT=/dev/ttyUSB0'; exit 1; }
	$(AVRDUDE) -p $(MCU) -c $(PROGRAMMER) -P "$(PORT)" -b $(UPLOAD_BAUD) -D -U flash:w:$(HEX):i
clean:
	$(RM) -r .build

# Host calculator tests use the host compiler and libm.
calculator-test:
	mkdir -p .build/test
	$(CC) -std=c99 -Wall -Wextra -Werror examples/jcalc-avr/calculator.c examples/jcalc-avr/test.c -lm -o .build/test/calculator-test
	.build/test/calculator-test

# Host simulation exercises logic only, not AVR instruction timing or interrupts.
HOST_FLAGS := -std=c99 -Wall -Wextra -Werror -D__AVR__ -DF_CPU=16000000UL -Itests/mock -I. -I$(COMMON)
test: test-twi test-jlog
	mkdir -p .build/test
	$(CC) $(HOST_FLAGS) tests/uart-test.c jac-uart.c $(COMMON)/jac-client-rx.c $(COMMON)/jac-client-strings.c -o .build/test/uart-test
	$(CC) $(HOST_FLAGS) -Os -ffunction-sections -fdata-sections tests/demo-test.c $(COMMON)/jac-client-rx.c $(COMMON)/jac-client-tx.c $(COMMON)/jac-client-strings.c -Wl,--gc-sections -o .build/test/demo-test
	$(CC) $(filter-out -DF_CPU=16000000UL,$(HOST_FLAGS)) -DF_CPU=18432000UL -Os -ffunction-sections -fdata-sections tests/demo-test.c $(COMMON)/jac-client-rx.c $(COMMON)/jac-client-tx.c $(COMMON)/jac-client-strings.c -Wl,--gc-sections -o .build/test/demo-test-18432
	.build/test/uart-test
	.build/test/demo-test
	.build/test/demo-test-18432
	sh tests/check-strings.sh $(NM) .build/test/demo-test

test-twi:
	mkdir -p .build/test
	$(CC) $(HOST_FLAGS) tests/twi-test.c TWI.c -o .build/test/twi-test
	.build/test/twi-test

test-jlog:
	mkdir -p .build/test
	$(CC) $(HOST_FLAGS) tests/jlog-test.c TWI.c examples/jlog-avr/clock-core.c examples/jlog-avr/display-spi.c $(COMMON)/jac-client-rx.c $(COMMON)/jac-client-tx.c $(COMMON)/jac-client-strings.c -o .build/test/jlog-test
	.build/test/jlog-test
	$(CC) $(HOST_FLAGS) -DJAC_CLIENT_COMPACT=1 tests/jlog-test.c TWI.c examples/jlog-avr/clock-core.c examples/jlog-avr/display-spi.c $(COMMON)/jac-client-rx.c $(COMMON)/jac-client-tx.c $(COMMON)/jac-client-strings.c -o .build/test/jlog-test-compact
	.build/test/jlog-test-compact
	$(CC) $(HOST_FLAGS) -DJAC_CLIENT_COMPACT=1 -DJLOG_LIVE_DISPLAY=0 tests/jlog-test.c TWI.c examples/jlog-avr/clock-core.c examples/jlog-avr/display-spi.c $(COMMON)/jac-client-rx.c $(COMMON)/jac-client-tx.c $(COMMON)/jac-client-strings.c -o .build/test/jlog-test-stock
	.build/test/jlog-test-stock
	$(CC) $(HOST_FLAGS) tests/external-log-test.c examples/jlog-avr/external-log.c -o .build/test/external-log-test
	.build/test/external-log-test
	$(CC) $(HOST_FLAGS) -DJAC_CLIENT_COMPACT=1 tests/jlog-external-test.c TWI.c examples/jlog-avr/clock-core.c examples/jlog-avr/display-spi.c examples/jlog-avr/external-log.c $(COMMON)/jac-client-rx.c $(COMMON)/jac-client-tx.c $(COMMON)/jac-client-strings.c -o .build/test/jlog-external-test
	.build/test/jlog-external-test

# Verify compact TX/RX and AVR program-memory API on the host.
test-compact:
	mkdir -p .build/test
	$(CC) $(HOST_FLAGS) -DJAC_CLIENT_COMPACT=1 ../../tests/client-compact-test.c $(COMMON)/jac-client-rx.c $(COMMON)/jac-client-tx.c $(COMMON)/jac-client-strings.c -o .build/test/compact-test
	.build/test/compact-test

# Stage only distributable sources, keeping the repository-relative layout.
package:
	rm -rf "$(STAGE)"
	mkdir -p "$(STAGE)/libraries/AVR" "$(STAGE)/libraries/common" "$(STAGE)/tests" "$(STAGE)/protocol" "$(DOWNLOADS)"
	cp Makefile README.md PACKAGE.md jac-uart.c jac-uart.h TWI.c TWI.h TWI.md "$(STAGE)/libraries/AVR/"
	cp -R examples tests images "$(STAGE)/libraries/AVR/"
	cp $(COMMON)/Makefile $(COMMON)/README.md $(COMMON)/jac-client*.c $(COMMON)/jac-client*.h "$(STAGE)/libraries/common/"
	cp ../../tests/client-tx-test.c ../../tests/client-rx-test.c ../../tests/client-values-test.c ../../tests/client-compact-test.c "$(STAGE)/tests/"
	cp ../../protocol/JAC-Protocol.md "$(STAGE)/protocol/"
	cp ../../LICENSE "$(STAGE)/"
	cp PACKAGE.md "$(STAGE)/README.md"
	rm -f "$(CURDIR)/.build/JACClient-AVR.zip"
	cd "$(CURDIR)/.build/package" && zip -qr "$(CURDIR)/.build/JACClient-AVR.zip" JACClient-AVR -x '*/.build/*' '*/.git/*' '*/.test-build/*'
	mv "$(CURDIR)/.build/JACClient-AVR.zip" "$(PACKAGE)"
