# Host-only tests. Native firmware is built via CMake/Pico SDK.
CC ?= cc
.PHONY: test
test: jpicdude
	mkdir -p .build/host
	$(CC) -std=c99 -Wall -Wextra -Werror -I. icsp.c tests/icsp-test.c -o .build/host/icsp-test
	.build/host/icsp-test
	$(CC) -std=c99 -Wall -Wextra -Werror -I. icsp.c tests/pic16-test.c -o .build/host/pic16-test
	.build/host/pic16-test
	$(CC) -std=c99 -Wall -Wextra -Werror -I. icsp.c tests/flash-test.c -o .build/host/flash-test
	.build/host/flash-test

	$(CC) -std=c99 -Wall -Wextra -Werror -I. icsp.c tests/image-test.c -o .build/host/image-test
	.build/host/image-test
	python3 tests/hex-test.py
	$(CC) -std=c99 -Wall -Wextra -Werror -I. status-led.c tests/status-led-test.c -o .build/host/status-led-test
	.build/host/status-led-test
	python3 tests/jpicdude-test.py
	$(CC) -std=c99 -Wall -Wextra -Werror -I. icsp-pic24.c tests/pic24-test.c -o .build/host/pic24-test
	.build/host/pic24-test
	$(CC) -std=c99 -Wall -Wextra -Werror -I. icsp-pic24.c tests/pic24-flash-test.c -o .build/host/pic24-flash-test
	.build/host/pic24-flash-test

# PIC target application, independent of the Pico programmer firmware.
XC8 ?= /opt/microchip/xc8/v4.00/bin/xc8-cc
DFP ?= /opt/microchip/packs/PIC18F-Q_DFP/1.31.492/xc8
PIC_BUILD := .build/pic18f27q43
.PHONY: heartbeat
heartbeat:
	mkdir -p $(PIC_BUILD)
	cd $(PIC_BUILD) && $(XC8) -mdfp="$(DFP)" -mcpu=18F27Q43 -Os -o heartbeat.elf ../../targets/pic18f27q43/heartbeat.c
	test -s $(PIC_BUILD)/heartbeat.hex
	cat $(PIC_BUILD)/heartbeat.hex

# Native Linux host utility (no Python or pyserial at runtime).
.PHONY: jpicdude
jpicdude: .build/host/jpicdude
.build/host/jpicdude: jpicdude.c pic16-profile.h
	mkdir -p .build/host
	$(CC) -std=c99 -O2 -Wall -Wextra -Werror $< -o $@

# Native PIC24 demo; use explicitly selected device linker script.
XC16_ROOT ?= /opt/microchip/xc16/v2.10
XC16 ?= $(XC16_ROOT)/bin/xc16-gcc
XC16_BIN2HEX ?= $(XC16_ROOT)/bin/xc16-bin2hex
PIC24_SCRIPT ?= $(XC16_ROOT)/support/PIC24F/gld/p24FJ64GA002.gld
PIC24_BUILD := .build/pic24fj64ga002
.PHONY: heartbeat24
heartbeat24:
	mkdir -p $(PIC24_BUILD)
	cd $(PIC24_BUILD) && $(XC16) -mcpu=24FJ64GA002 -O1 -Wl,--script="$(PIC24_SCRIPT)",--report-mem,-Map=heartbeat.map -o heartbeat.elf ../../targets/pic24fj64ga002/heartbeat.c
	cd $(PIC24_BUILD) && $(XC16_BIN2HEX) heartbeat.elf
	test -s $(PIC24_BUILD)/heartbeat.hex

# PIC16 independent hardware PWM heartbeat.
PIC16_DFP ?= $(shell find /opt/microchip/packs/PIC16F1xxxx_DFP -mindepth 2 -maxdepth 2 -type d -name xc8 2>/dev/null | sort -V | tail -1)
PIC16_BUILD := .build/pic16f18446
.PHONY: heartbeat16
heartbeat16:
	@test -n "$(PIC16_DFP)" && test -d "$(PIC16_DFP)" || { echo "PIC16F1xxxx_DFP not found; set PIC16_DFP to its xc8 directory."; exit 1; }
	mkdir -p $(PIC16_BUILD)
	cd $(PIC16_BUILD) && $(XC8) -mdfp="$(PIC16_DFP)" -mcpu=16F18446 -Os -o heartbeat.elf ../../targets/pic16f18446/heartbeat.c
	test -s $(PIC16_BUILD)/heartbeat.hex
