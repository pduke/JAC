# JAC - Paul Duke - MIT. Native PIC18 calculator.
XC8 ?= /opt/microchip/xc8/v4.00/bin/xc8-cc
DFP ?= /opt/microchip/packs/PIC18F-Q_DFP/1.31.492/xc8
COMPACT ?= 1
BAUD ?= 115200
OPT ?= -Os
COMMON := ../common
APP := examples/jcalc-pic
BUILD := .build/pic18f27q43-$(BAUD)-$(COMPACT)-$(patsubst -%,%,$(OPT))
CORE := $(COMMON)/jac-client-tx.c $(COMMON)/jac-client-rx.c $(COMMON)/jac-client-strings.c
SOURCES := platform.c $(APP)/main.c $(APP)/calculator.c $(CORE)
HEADERS := $(wildcard *.h $(APP)/*.h $(COMMON)/*.h)
HEX := $(BUILD)/jcalc-pic.hex
.PHONY: all test clean
all: $(HEX)
$(HEX): $(SOURCES) $(HEADERS) Makefile
	mkdir -p $(BUILD)
	cd $(BUILD) && $(XC8) -mdfp="$(DFP)" -mcpu=18F27Q43 $(OPT) -std=c99 -I$(CURDIR) -I$(abspath $(COMMON)) -I$(abspath $(APP)) -DJAC_PIC_BAUD=$(BAUD) -DJAC_CLIENT_COMPACT=$(COMPACT) -DJAC_RX_SIZE=128 -o jcalc-pic.elf $(abspath $(SOURCES))
	test -s $@
test:
	mkdir -p .build/test
	$(CC) -std=c99 -Wall -Wextra -Werror $(APP)/calculator.c $(APP)/test.c -lm -o .build/test/engine
	.build/test/engine
	$(CC) -std=c99 -Wall -Wextra -Werror -DJAC_HOST_TEST -DJAC_PIC_BAUD=$(BAUD) -DJAC_CLIENT_COMPACT=0 -DJAC_RX_SIZE=128 -I. -I$(COMMON) -I$(APP) $(APP)/main.c $(APP)/calculator.c tests/calculator-host.c $(CORE) -lm -o .build/test/verbose
	.build/test/verbose
	$(CC) -std=c99 -Wall -Wextra -Werror -DJAC_HOST_TEST -DJAC_PIC_BAUD=$(BAUD) -DJAC_CLIENT_COMPACT=1 -DJAC_RX_SIZE=128 -I. -I$(COMMON) -I$(APP) $(APP)/main.c $(APP)/calculator.c tests/calculator-host.c $(CORE) -lm -o .build/test/compact
	.build/test/compact
clean:
	rm -rf .build

# Standalone Bluetooth provisioning utility; not linked into jcalc.
BTAPP := examples/jbtconfig-pic
BTBUILD := .build/pic18f27q43-btconfig
BTSOURCES := $(BTAPP)/main.c $(BTAPP)/config.c
BTHex := $(BTBUILD)/jbtconfig-pic.hex
.PHONY: btconfig test-btconfig
btconfig: $(BTHex)
$(BTHex): $(BTSOURCES) $(BTAPP)/config.h Makefile
	mkdir -p $(BTBUILD)
	cd $(BTBUILD) && $(XC8) -mdfp="$(DFP)" -mcpu=18F27Q43 -Os -std=c99 -I$(abspath $(BTAPP)) -o jbtconfig-pic.elf $(abspath $(BTSOURCES))
	test -s $@
test-btconfig:
	mkdir -p .build/test
	$(CC) -std=c99 -Wall -Wextra -Werror -I$(BTAPP) $(BTAPP)/config.c tests/btconfig-host.c -o .build/test/btconfig
	.build/test/btconfig

# PIC16F18446 compile-only feasibility target; not a programmable release.
PIC16_DFP ?= $(shell find /opt/microchip/packs/PIC16F1xxxx_DFP -mindepth 2 -maxdepth 2 -type d -name xc8 2>/dev/null | sort -V | tail -1)
PIC16_BUILD := .build/pic16f18446-$(BAUD)-$(COMPACT)-$(patsubst -%,%,$(OPT))
PIC16_SOURCES := platform-pic16.c $(APP)/main.c $(APP)/calculator.c $(CORE)
.PHONY: pic16
pic16:
	@test -n "$(PIC16_DFP)" && test -d "$(PIC16_DFP)" || { echo "PIC16F1xxxx_DFP not found; set PIC16_DFP to its xc8 directory."; exit 1; }
	mkdir -p $(PIC16_BUILD)
	cd $(PIC16_BUILD) && $(XC8) -mdfp="$(PIC16_DFP)" -mcpu=16F18446 $(OPT) -std=c99 -I$(CURDIR) -I$(abspath $(COMMON)) -I$(abspath $(APP)) -DJAC_PIC16=1 -DJAC_PIC_BAUD=$(BAUD) -DJAC_CLIENT_COMPACT=$(COMPACT) -DJAC_RX_SIZE=128 -o jcalc-pic16.elf $(abspath $(PIC16_SOURCES))
	test -s $(PIC16_BUILD)/jcalc-pic16.hex

# PIC24FJ64GA002 native calculator.
XC16 ?= /opt/microchip/xc16/v2.10/bin/xc16-gcc
XC16_BIN2HEX ?= /opt/microchip/xc16/v2.10/bin/xc16-bin2hex
PIC24_SCRIPT ?= /opt/microchip/xc16/v2.10/support/PIC24F/gld/p24FJ64GA002.gld
PIC24_BUILD := .build/pic24fj64ga002-$(BAUD)-$(COMPACT)-$(patsubst -%,%,$(OPT))
PIC24_SOURCES := platform-pic24.c $(APP)/main.c $(APP)/calculator.c $(CORE)
.PHONY: pic24
pic24:
	mkdir -p $(PIC24_BUILD)
	cd $(PIC24_BUILD) && $(XC16) -mcpu=24FJ64GA002 $(OPT) -std=c99 -I$(CURDIR) -I$(abspath $(COMMON)) -I$(abspath $(APP)) -DJAC_PIC24=1 -DJAC_PIC_BAUD=$(BAUD) -DJAC_CLIENT_COMPACT=$(COMPACT) -DJAC_RX_SIZE=128 -Wl,--script="$(PIC24_SCRIPT)",--report-mem,-Map=jcalc-pic24.map -o jcalc-pic24.elf $(abspath $(PIC24_SOURCES)) -lm
	test -s $(PIC24_BUILD)/jcalc-pic24.elf
	cd $(PIC24_BUILD) && $(XC16_BIN2HEX) jcalc-pic24.elf
	test -s $(PIC24_BUILD)/jcalc-pic24.hex
