# JAC - Paul Duke - MIT. Initial NUCLEO-F303K8 calculator build.
ARM_CC ?= arm-none-eabi-gcc
ARM_SIZE ?= arm-none-eabi-size
ARM_OBJCOPY ?= arm-none-eabi-objcopy
COMPACT ?= 1
BAUD ?= 115200
COMMON := ../common
EXAMPLE := jcalc-stm32
APP := examples/$(EXAMPLE)
BUILD := .build/stm32f303k8-64000000-$(BAUD)-$(COMPACT)
ARCH := -mcpu=cortex-m4 -mthumb -mfpu=fpv4-sp-d16 -mfloat-abi=hard
CPPFLAGS := -I. -I$(COMMON) -I$(APP) -DF_CPU=64000000UL -DBAUD=$(BAUD) -DJAC_CLIENT_COMPACT=$(COMPACT) -DJAC_RX_SIZE=128
CFLAGS := $(ARCH) -Os -std=gnu99 -Wall -Wextra -Werror -ffunction-sections -fdata-sections
CORE := $(COMMON)/jac-client-tx.c $(COMMON)/jac-client-rx.c $(COMMON)/jac-client-strings.c
SOURCES := platform.c libc-memory.c $(APP)/main.c $(APP)/calculator.c $(CORE)
HEADERS := $(wildcard *.h $(APP)/*.h $(COMMON)/*.h)
ELF := $(BUILD)/$(EXAMPLE).elf
BIN := $(BUILD)/$(EXAMPLE).bin
.PHONY: all size test clean
all: $(BIN)
$(ELF): $(SOURCES) $(HEADERS) startup.S stm32f303k8.ld Makefile
	mkdir -p $(BUILD)
	$(ARM_CC) $(CPPFLAGS) $(CFLAGS) -nostartfiles --specs=nano.specs --specs=nosys.specs -T stm32f303k8.ld -Wl,--gc-sections,-Map,$(BUILD)/$(EXAMPLE).map -u _printf_float startup.S $(SOURCES) -lm -o $@
$(BIN): $(ELF)
	$(ARM_OBJCOPY) -O binary $< $@
size: $(ELF)
	$(ARM_SIZE) $<
test:
	mkdir -p .build/test
	$(CC) -std=c99 -Wall -Wextra -Werror $(APP)/calculator.c $(APP)/test.c -lm -o .build/test/engine
	.build/test/engine
	$(CC) -std=c99 -Wall -Wextra -Werror -DJAC_HOST_TEST -DJAC_CLIENT_COMPACT=0 -DJAC_RX_SIZE=128 -I. -I$(COMMON) -I$(APP) $(APP)/main.c $(APP)/calculator.c tests/calculator-host.c $(CORE) -lm -o .build/test/verbose
	.build/test/verbose
	$(CC) -std=c99 -Wall -Wextra -Werror -DJAC_HOST_TEST -DJAC_CLIENT_COMPACT=1 -DJAC_RX_SIZE=128 -I. -I$(COMMON) -I$(APP) $(APP)/main.c $(APP)/calculator.c tests/calculator-host.c $(CORE) -lm -o .build/test/compact
	.build/test/compact
clean:
	rm -rf .build
