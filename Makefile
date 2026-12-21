# JAC - Paul Duke - MIT
# Local distribution builds; no release or upload actions.
.PHONY: help dist dist-linux dist-source dist-embedded test-embedded
.DEFAULT_GOAL := help
help:
	@echo 'make dist          Build and collect all nine development packages'
	@echo 'make dist-linux    Build five Linux Debian packages'
	@echo 'make dist-source   Build two standalone Linux source archives'
	@echo 'make dist-embedded Build AVR and Arduino ZIPs'
	@echo 'make test-embedded Run common, AVR, Arduino and STM32 host tests'

dist-linux:
	$(MAKE) -C consoles/Linux deb
	$(MAKE) -C consoles/Linux deb-arm64
	$(MAKE) -C libraries/Linux deb
	$(MAKE) -C libraries/Linux deb-arm64
	$(MAKE) -C libraries/Linux deb-armv6

dist-source:
	JAC_PACKAGE_VERSION=1.0.0 $(MAKE) -C consoles/Linux dist-source
	JAC_PACKAGE_VERSION=1.0.0 $(MAKE) -C libraries/Linux dist-source

dist-embedded:
	$(MAKE) -C libraries/AVR package
	$(MAKE) -C libraries/Arduino package

test-embedded:
	$(MAKE) -C libraries/common test
	$(MAKE) -C libraries/common COMPACT=1 test
	$(MAKE) -C libraries/AVR test test-compact calculator-test
	$(MAKE) -C libraries/Arduino test test-avr-api test-calculator
	$(MAKE) -C libraries/STM32 test

# Sequential submakes keep the package builders and their staging areas isolated.
dist:
	$(MAKE) dist-linux
	$(MAKE) dist-source
	$(MAKE) dist-embedded
	bash packaging/collect-distributions.sh
