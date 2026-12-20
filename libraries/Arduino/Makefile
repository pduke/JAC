# JAC - Paul Duke - MIT
CC ?= cc
CXX ?= c++
CLI ?= arduino-cli
FQBN ?= arduino:avr:uno
PORT ?=
EXAMPLE ?= jsmoke-arduino
SKETCH := examples/$(EXAMPLE)
SMOKE := examples/jsmoke-arduino
BUILD := $(CURDIR)/.build
STAGE := $(BUILD)/libraries/JACClient
BOARD_BUILD := $(BUILD)/board
ifneq ($(EXAMPLE),jsmoke-arduino)
BOARD_BUILD := $(BUILD)/board-$(EXAMPLE)
endif
COMMON := ../common
DOWNLOADS := $(abspath ../../downloads)
PACKAGE := $(DOWNLOADS)/JACClient-Arduino.zip
.PHONY: all stage test test-avr-api test-calculator upload size package clean
all: stage
	$(CLI) compile --fqbn $(FQBN) --libraries "$(BUILD)/libraries" --build-path "$(BOARD_BUILD)" "$(SKETCH)"
stage:
	rm -rf "$(STAGE)"
	mkdir -p "$(STAGE)/src" "$(STAGE)/examples/jsmoke-arduino" "$(STAGE)/examples/jcalc-arduino"
	cp $(COMMON)/jac-client-tx.c $(COMMON)/jac-client-rx.c $(COMMON)/jac-client.h $(COMMON)/jac-client-values.h $(COMMON)/jac-client-strings.h $(COMMON)/jac-client-strings.c $(COMMON)/jac-client-keywords.h JACClient.cpp JACClient.h "$(STAGE)/src/"
	# Arduino uses one header setting, never a compiler or sketch override.
	sed -i '/^\/\* JSON mode:/,/^#endif$$/c\/* JSON mode: 0 = Verbose, 1 = Compact. Edit the #define below. */\n#ifdef JAC_CLIENT_COMPACT\n#error Set JAC_CLIENT_COMPACT in jac-client-keywords.h, not externally\n#endif\n#define JAC_CLIENT_COMPACT 1' "$(STAGE)/src/jac-client-keywords.h"
	grep -qx '#define JAC_CLIENT_COMPACT 1' "$(STAGE)/src/jac-client-keywords.h"
	cp library.properties README.md ../../LICENSE "$(STAGE)/"
	cp $(SMOKE)/jsmoke-arduino.ino "$(STAGE)/examples/jsmoke-arduino/"
	cp examples/jcalc-arduino/jcalc-arduino.ino examples/jcalc-arduino/calculator.c examples/jcalc-arduino/calculator.h examples/jcalc-arduino/benchmark-pi.h examples/jcalc-arduino/README.md "$(STAGE)/examples/jcalc-arduino/"
	cp -a examples/jcalc-arduino/images "$(STAGE)/examples/jcalc-arduino/"
test:
	mkdir -p .build/test
	$(CC) -std=c99 -Wall -Wextra -Werror -c $(COMMON)/jac-client-tx.c -o .build/test/jac-client-tx.o
	$(CC) -std=c99 -Wall -Wextra -Werror -c $(COMMON)/jac-client-rx.c -o .build/test/jac-client-rx.o
	$(CC) -std=c99 -Wall -Wextra -Werror -c $(COMMON)/jac-client-strings.c -o .build/test/jac-client-strings.o
	$(CXX) -std=c++11 -Wall -Wextra -Werror -Itests -I. -I$(COMMON) -c JACClient.cpp -o .build/test/adapter.o
	$(CXX) -std=c++11 -Wall -Wextra -Werror -Itests -I. -I$(COMMON) -x c++ -c $(SMOKE)/jsmoke-arduino.ino -o .build/test/sketch.o
	$(CXX) -std=c++11 -Wall -Wextra -Werror -Itests -I. -I$(COMMON) -c tests/test.cpp -o .build/test/test.o
	$(CXX) .build/test/jac-client-strings.o .build/test/jac-client-tx.o .build/test/jac-client-rx.o .build/test/adapter.o .build/test/sketch.o .build/test/test.o -o .build/test/test
	.build/test/test
# Exercise the AVR flash-string C++ overloads on the host, using the AVR shim.
test-avr-api:
	mkdir -p .build/test-avr
	$(CC) -std=c99 -Wall -Wextra -Werror -D__AVR__ -I../AVR/tests/mock -c $(COMMON)/jac-client-tx.c -o .build/test-avr/jac-client-tx.o
	$(CC) -std=c99 -Wall -Wextra -Werror -D__AVR__ -I../AVR/tests/mock -c $(COMMON)/jac-client-rx.c -o .build/test-avr/jac-client-rx.o
	$(CC) -std=c99 -Wall -Wextra -Werror -D__AVR__ -I../AVR/tests/mock -c $(COMMON)/jac-client-strings.c -o .build/test-avr/jac-client-strings.o
	$(CXX) -std=c++11 -Wall -Wextra -Werror -D__AVR__ -I../AVR/tests/mock -Itests -I. -I$(COMMON) -c JACClient.cpp -o .build/test-avr/adapter.o
	$(CXX) -std=c++11 -Wall -Wextra -Werror -D__AVR__ -I../AVR/tests/mock -Itests -I. -I$(COMMON) -x c++ -c $(SMOKE)/jsmoke-arduino.ino -o .build/test-avr/sketch.o
	$(CXX) -std=c++11 -Wall -Wextra -Werror -D__AVR__ -I../AVR/tests/mock -Itests -I. -I$(COMMON) -c tests/test.cpp -o .build/test-avr/test.o
	$(CXX) .build/test-avr/jac-client-strings.o .build/test-avr/jac-client-tx.o .build/test-avr/jac-client-rx.o .build/test-avr/adapter.o .build/test-avr/sketch.o .build/test-avr/test.o -o .build/test-avr/test
	.build/test-avr/test
test-calculator: stage
	bash tests/test-calculator.sh "$(STAGE)/src"
upload: all
	@test -n "$(PORT)" || { echo 'Specify PORT=/dev/ttyACM0 (see arduino-cli board list)'; exit 1; }
	$(CLI) upload --fqbn $(FQBN) --port "$(PORT)" --input-dir "$(BOARD_BUILD)" "$(SKETCH)"
size: all
	@echo 'Flash and SRAM usage are reported by Arduino CLI above (where supported).'
package: stage
	mkdir -p "$(DOWNLOADS)"
	rm -f "$(BUILD)/JACClient-Arduino.zip"
	cd "$(BUILD)/libraries" && zip -qr "$(BUILD)/JACClient-Arduino.zip" JACClient
	mv "$(BUILD)/JACClient-Arduino.zip" "$(PACKAGE)"
clean:
	rm -rf .build .test-build
