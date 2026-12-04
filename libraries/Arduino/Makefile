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
.PHONY: all stage test upload size package clean
all: stage
	$(CLI) compile --fqbn $(FQBN) --libraries "$(BUILD)/libraries" --build-path "$(BUILD)/board" "$(SKETCH)"
stage:
	mkdir -p "$(STAGE)/src" "$(STAGE)/examples/LibrarySmokeTest"
	cp $(COMMON)/jac.c $(COMMON)/jac-rx.c $(COMMON)/jac.h JACClient.cpp JACClient.h "$(STAGE)/src/"
	cp library.properties "$(STAGE)/"
	cp $(SKETCH)/LibrarySmokeTest.ino "$(STAGE)/examples/LibrarySmokeTest/"
test:
	mkdir -p .test-build
	$(CC) -std=c99 -Wall -Wextra -Werror -c $(COMMON)/jac.c -o .test-build/jac.o
	$(CC) -std=c99 -Wall -Wextra -Werror -c $(COMMON)/jac-rx.c -o .test-build/jac-rx.o
	$(CXX) -std=c++11 -Wall -Wextra -Werror -Itests -I. -I$(COMMON) -c JACClient.cpp -o .test-build/adapter.o
	$(CXX) -std=c++11 -Wall -Wextra -Werror -Itests -I. -I$(COMMON) -x c++ -c $(SKETCH)/LibrarySmokeTest.ino -o .test-build/sketch.o
	$(CXX) -std=c++11 -Wall -Wextra -Werror -Itests -I. -I$(COMMON) -c tests/test.cpp -o .test-build/test.o
	$(CXX) .test-build/jac.o .test-build/jac-rx.o .test-build/adapter.o .test-build/sketch.o .test-build/test.o -o .test-build/test
	.test-build/test
upload: all
	@test -n "$(PORT)" || { echo 'Specify PORT=/dev/ttyACM0 (see arduino-cli board list)'; exit 1; }
	$(CLI) upload --fqbn $(FQBN) --port "$(PORT)" --input-dir "$(BUILD)/board" "$(SKETCH)"
size: all
	@echo 'Flash and SRAM usage are reported by Arduino CLI above (where supported).'
package: stage
	cd "$(BUILD)/libraries" && zip -qr "$(BUILD)/JACClient.zip" JACClient
clean:
	rm -rf .build .test-build
