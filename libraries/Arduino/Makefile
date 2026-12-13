# JAC - Paul Duke - MIT
CC ?= cc
CXX ?= c++
CLI ?= arduino-cli
FQBN ?= arduino:avr:uno
PORT ?=
SKETCH := examples/LibrarySmokeTest
BUILD := $(CURDIR)/.build
STAGE := $(BUILD)/libraries/JACClient
COMMON := ../common
DOWNLOADS := $(abspath ../../downloads)
PACKAGE := $(DOWNLOADS)/JACClient-Arduino.zip
.PHONY: all stage test test-avr-api upload size package clean
all: stage
	$(CLI) compile --fqbn $(FQBN) --libraries "$(BUILD)/libraries" --build-path "$(BUILD)/board" "$(SKETCH)"
stage:
	rm -rf "$(STAGE)"
	mkdir -p "$(STAGE)/src" "$(STAGE)/examples/LibrarySmokeTest"
	cp $(COMMON)/jac-client-tx.c $(COMMON)/jac-client-rx.c $(COMMON)/jac-client.h $(COMMON)/jac-client-values.h $(COMMON)/jac-client-strings.h $(COMMON)/jac-client-strings.c JACClient.cpp JACClient.h "$(STAGE)/src/"
	cp library.properties README.md ../../LICENSE "$(STAGE)/"
	cp $(SKETCH)/LibrarySmokeTest.ino "$(STAGE)/examples/LibrarySmokeTest/"
test:
	mkdir -p .build/test
	$(CC) -std=c99 -Wall -Wextra -Werror -c $(COMMON)/jac-client-tx.c -o .build/test/jac-client-tx.o
	$(CC) -std=c99 -Wall -Wextra -Werror -c $(COMMON)/jac-client-rx.c -o .build/test/jac-client-rx.o
	$(CC) -std=c99 -Wall -Wextra -Werror -c $(COMMON)/jac-client-strings.c -o .build/test/jac-client-strings.o
	$(CXX) -std=c++11 -Wall -Wextra -Werror -Itests -I. -I$(COMMON) -c JACClient.cpp -o .build/test/adapter.o
	$(CXX) -std=c++11 -Wall -Wextra -Werror -Itests -I. -I$(COMMON) -x c++ -c $(SKETCH)/LibrarySmokeTest.ino -o .build/test/sketch.o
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
	$(CXX) -std=c++11 -Wall -Wextra -Werror -D__AVR__ -I../AVR/tests/mock -Itests -I. -I$(COMMON) -x c++ -c $(SKETCH)/LibrarySmokeTest.ino -o .build/test-avr/sketch.o
	$(CXX) -std=c++11 -Wall -Wextra -Werror -D__AVR__ -I../AVR/tests/mock -Itests -I. -I$(COMMON) -c tests/test.cpp -o .build/test-avr/test.o
	$(CXX) .build/test-avr/jac-client-strings.o .build/test-avr/jac-client-tx.o .build/test-avr/jac-client-rx.o .build/test-avr/adapter.o .build/test-avr/sketch.o .build/test-avr/test.o -o .build/test-avr/test
	.build/test-avr/test
upload: all
	@test -n "$(PORT)" || { echo 'Specify PORT=/dev/ttyACM0 (see arduino-cli board list)'; exit 1; }
	$(CLI) upload --fqbn $(FQBN) --port "$(PORT)" --input-dir "$(BUILD)/board" "$(SKETCH)"
size: all
	@echo 'Flash and SRAM usage are reported by Arduino CLI above (where supported).'
package: stage
	mkdir -p "$(DOWNLOADS)"
	rm -f "$(BUILD)/JACClient-Arduino.zip"
	cd "$(BUILD)/libraries" && zip -qr "$(BUILD)/JACClient-Arduino.zip" JACClient
	mv "$(BUILD)/JACClient-Arduino.zip" "$(PACKAGE)"
clean:
	rm -rf .build .test-build
