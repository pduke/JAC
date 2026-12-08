# JAC - JSON Automation Console
# File: Makefile
# Description: Native AVR library and smoke test build.
# Author: Paul Duke
# Created: 2026-12-04
# SPDX-License-Identifier: MIT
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
LIB := $(BUILD)/libjacclient.a
ELF := $(BUILD)/LibrarySmokeTest.elf
HEX := $(BUILD)/LibrarySmokeTest.hex
.PHONY: all library size upload clean test check-strings package
all: $(HEX)
library: $(LIB) $(BUILD)/jac-uart.o
$(BUILD):
	mkdir -p $@
$(BUILD)/jac-client-%.o: $(COMMON)/jac-client-%.c $(COMMON)/jac-client.h $(COMMON)/jac-client-values.h $(COMMON)/jac-client-strings.h | $(BUILD)
	$(AVR_CC) $(CPPFLAGS) $(CFLAGS) -c $< -o $@
$(LIB): $(BUILD)/jac-client-tx.o $(BUILD)/jac-client-rx.o $(BUILD)/jac-client-strings.o
	$(AVR_AR) rcs $@ $^
$(BUILD)/jac-uart.o: jac-uart.c jac-uart.h $(COMMON)/jac-client.h $(COMMON)/jac-client-values.h $(COMMON)/jac-client-strings.h | $(BUILD)
	$(AVR_CC) $(CPPFLAGS) $(CFLAGS) -c $< -o $@
$(BUILD)/main.o: examples/LibrarySmokeTest/main.c jac-uart.h $(COMMON)/jac-client.h $(COMMON)/jac-client-values.h $(COMMON)/jac-client-strings.h | $(BUILD)
	$(AVR_CC) $(CPPFLAGS) $(CFLAGS) -c $< -o $@
$(ELF): $(BUILD)/main.o $(BUILD)/jac-uart.o $(LIB)
	$(AVR_CC) $(CFLAGS) -Wl,--gc-sections $^ -o $@
$(HEX): $(ELF)
	$(AVR_OBJCOPY) -O ihex -R .eeprom $< $@
size: $(ELF)
	$(AVR_SIZE) -C --mcu=$(MCU) $(ELF)
	$(AVR_SIZE) $(BUILD)/jac-client-tx.o $(BUILD)/jac-client-rx.o $(BUILD)/jac-client-strings.o $(BUILD)/jac-uart.o $(BUILD)/main.o
check-strings: $(ELF)
	sh tests/check-strings.sh $(AVR_NM) $(ELF)
upload: $(HEX)
	@test -n "$(PORT)" || { echo 'Specify PORT=/dev/ttyUSB0'; exit 1; }
	$(AVRDUDE) -p $(MCU) -c $(PROGRAMMER) -P "$(PORT)" -b $(UPLOAD_BAUD) -D -U flash:w:$(HEX):i
clean:
	$(RM) -r .build

# Host simulation exercises logic only, not AVR instruction timing or interrupts.
HOST_FLAGS := -std=c99 -Wall -Wextra -Werror -D__AVR__ -DF_CPU=16000000UL -Itests/mock -I. -I$(COMMON)
test:
	mkdir -p .build/test
	$(CC) $(HOST_FLAGS) tests/uart-test.c jac-uart.c $(COMMON)/jac-client-rx.c $(COMMON)/jac-client-strings.c -o .build/test/uart-test
	$(CC) $(HOST_FLAGS) -Os -ffunction-sections -fdata-sections tests/demo-test.c $(COMMON)/jac-client-rx.c $(COMMON)/jac-client-tx.c $(COMMON)/jac-client-strings.c -Wl,--gc-sections -o .build/test/demo-test
	$(CC) $(filter-out -DF_CPU=16000000UL,$(HOST_FLAGS)) -DF_CPU=18432000UL -Os -ffunction-sections -fdata-sections tests/demo-test.c $(COMMON)/jac-client-rx.c $(COMMON)/jac-client-tx.c $(COMMON)/jac-client-strings.c -Wl,--gc-sections -o .build/test/demo-test-18432
	.build/test/uart-test
	.build/test/demo-test
	.build/test/demo-test-18432
	sh tests/check-strings.sh $(NM) .build/test/demo-test

# Stage only distributable sources, keeping the repository-relative layout.
package:
	rm -rf "$(STAGE)"
	mkdir -p "$(STAGE)/libraries/AVR" "$(STAGE)/libraries/common" "$(STAGE)/tests" "$(STAGE)/protocol" "$(DOWNLOADS)"
	cp Makefile README.md PACKAGE.md jac-uart.c jac-uart.h "$(STAGE)/libraries/AVR/"
	cp -R examples tests images "$(STAGE)/libraries/AVR/"
	cp $(COMMON)/Makefile $(COMMON)/README.md $(COMMON)/jac-client*.c $(COMMON)/jac-client*.h "$(STAGE)/libraries/common/"
	cp ../../tests/client-tx-test.c ../../tests/client-rx-test.c ../../tests/client-values-test.c "$(STAGE)/tests/"
	cp ../../protocol/JAC-Protocol.md "$(STAGE)/protocol/"
	cp ../../LICENSE "$(STAGE)/"
	cp PACKAGE.md "$(STAGE)/README.md"
	rm -f "$(CURDIR)/.build/JACClient-AVR.zip"
	cd "$(CURDIR)/.build/package" && zip -qr "$(CURDIR)/.build/JACClient-AVR.zip" JACClient-AVR -x '*/.build/*' '*/.git/*' '*/.test-build/*'
	mv "$(CURDIR)/.build/JACClient-AVR.zip" "$(PACKAGE)"
