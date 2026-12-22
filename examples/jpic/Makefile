# Host-only tests. Native firmware is built via CMake/Pico SDK.
CC ?= cc
.PHONY: test
test: jpicdude
	mkdir -p .build/host
	$(CC) -std=c99 -Wall -Wextra -Werror -I. icsp.c tests/icsp-test.c -o .build/host/icsp-test
	.build/host/icsp-test
	$(CC) -std=c99 -Wall -Wextra -Werror -I. icsp.c tests/flash-test.c -o .build/host/flash-test
	.build/host/flash-test

	$(CC) -std=c99 -Wall -Wextra -Werror -I. icsp.c tests/image-test.c -o .build/host/image-test
	.build/host/image-test
	python3 tests/hex-test.py
	$(CC) -std=c99 -Wall -Wextra -Werror -I. status-led.c tests/status-led-test.c -o .build/host/status-led-test
	.build/host/status-led-test
	python3 tests/jpicdude-test.py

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
.build/host/jpicdude: jpicdude.c
	mkdir -p .build/host
	$(CC) -std=c99 -O2 -Wall -Wextra -Werror $< -o $@
