# JAC - Paul Duke - MIT. Native STM32 calculator builds.
ARM_CC ?= arm-none-eabi-gcc
ARM_SIZE ?= arm-none-eabi-size
ARM_OBJCOPY ?= arm-none-eabi-objcopy
COMPACT ?= 1
BAUD ?= 115200
BOARD ?= stm32f303k8
OPT ?= -Os
ifeq ($(BOARD),stm32f303k8)
CPU_HZ := 64000000
PLATFORM := platform.c
TARGET_FLAGS :=
else ifeq ($(BOARD),stm32f446re)
CPU_HZ := 180000000
PLATFORM := platform-f446re.c
TARGET_FLAGS := -DJAC_STM32_F446RE
else
$(error Unsupported BOARD $(BOARD))
endif
LINKER := $(BOARD).ld
COMMON := ../common
EXAMPLE := jcalc-stm32
APP := examples/$(EXAMPLE)
BUILD := .build/$(BOARD)-$(CPU_HZ)-$(BAUD)-$(COMPACT)$(if $(filter -Os,$(OPT)),,-$(patsubst -%,%,$(OPT)))
ARCH := -mcpu=cortex-m4 -mthumb -mfpu=fpv4-sp-d16 -mfloat-abi=hard
CPPFLAGS := -I. -I$(COMMON) -I$(APP) -DF_CPU=$(CPU_HZ)UL $(TARGET_FLAGS) -DBAUD=$(BAUD) -DJAC_CLIENT_COMPACT=$(COMPACT) -DJAC_RX_SIZE=128
CFLAGS := $(ARCH) $(OPT) -std=gnu99 -Wall -Wextra -Werror -ffunction-sections -fdata-sections
CORE := $(COMMON)/jac-client-tx.c $(COMMON)/jac-client-rx.c $(COMMON)/jac-client-strings.c
SOURCES := $(PLATFORM) libc-memory.c $(APP)/main.c $(APP)/calculator.c $(CORE)
HEADERS := $(wildcard *.h $(APP)/*.h $(COMMON)/*.h)
ELF := $(BUILD)/$(EXAMPLE).elf
BIN := $(BUILD)/$(EXAMPLE).bin
.PHONY: all size test clean
all: $(BIN)
$(ELF): $(SOURCES) $(HEADERS) startup.S $(LINKER) Makefile
	mkdir -p $(BUILD)
	$(ARM_CC) $(CPPFLAGS) $(CFLAGS) -nostartfiles --specs=nano.specs --specs=nosys.specs -T $(LINKER) -Wl,--gc-sections,-Map,$(BUILD)/$(EXAMPLE).map -u _printf_float startup.S $(SOURCES) -lm -o $@
$(BIN): $(ELF)
	$(ARM_OBJCOPY) -O binary $< $@
size: $(ELF)
	$(ARM_SIZE) $<
test:
	mkdir -p .build/test
	$(CC) -std=c99 -Wall -Wextra -Werror $(APP)/calculator.c $(APP)/test.c -lm -o .build/test/engine
	.build/test/engine
	$(CC) -std=c99 -Wall -Wextra -Werror -DJAC_HOST_TEST -DF_CPU=$(CPU_HZ)UL $(TARGET_FLAGS) -DBAUD=$(BAUD) -DJAC_CLIENT_COMPACT=0 -DJAC_RX_SIZE=128 -I. -I$(COMMON) -I$(APP) $(APP)/main.c $(APP)/calculator.c tests/calculator-host.c $(CORE) -lm -o .build/test/verbose
	.build/test/verbose
	$(CC) -std=c99 -Wall -Wextra -Werror -DJAC_HOST_TEST -DF_CPU=$(CPU_HZ)UL $(TARGET_FLAGS) -DBAUD=$(BAUD) -DJAC_CLIENT_COMPACT=1 -DJAC_RX_SIZE=128 -I. -I$(COMMON) -I$(APP) $(APP)/main.c $(APP)/calculator.c tests/calculator-host.c $(CORE) -lm -o .build/test/compact
	.build/test/compact
clean:
	rm -rf .build
