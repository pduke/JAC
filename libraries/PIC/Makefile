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
