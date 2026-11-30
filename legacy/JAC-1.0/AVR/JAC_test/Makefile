PGMR=NANOISP
PGMR_COM_PORT=/dev/ttyUSB0
PGMR_COM_BAUD=38400
AVRDUDE_FLAGS=-C avrdude.rs

MCU=atmega328p
F_CPU=7372800UL
BAUD=115200L

#	ATmega328P fuse values
# - external crystal, preserve eeprom on chip erase, 1.8v BOD
LFUSE = F7
HFUSE = D4
EFUSE = FE
LOCK = FF

all: JAC_test.hex

.SECONDARY:

JAC_test.o: JAC_test.c jsmn.h Makefile jsmn.o
	avr-gcc -g -Os -Wall -mmcu=$(MCU) -mcall-prologues \
		$< -o $@ jsmn.o \
		-Wl,-u,vfprintf -lprintf_flt -Wl,-u,vfscanf -lscanf_flt -lm \
		-Wl,-Map=$@.map \
		-DF_CPU=$(F_CPU) -DBAUD=$(BAUD)  

jsmn.o: jsmn.c jsmn.h Makefile
	avr-gcc -g -Os -c -Wall -mmcu=$(MCU) $< -o $@

JAC_test.ass: JAC_test.o
	avr-objdump -S -d $< > $@
	
JAC_test.hex: JAC_test.o JAC_test.ass
	avr-objcopy -j .text -j .data -O ihex $< $@
	avr-size -A $@ 

install: JAC_test.hex
	avrdude $(AVRDUDE_FLAGS) -c $(PGMR) -p $(MCU) -b $(PGMR_COM_BAUD) -P $(PGMR_COM_PORT) \
		-U flash:w:$<:a

verify: JAC_test.hex
	avrdude $(AVRDUDE_FLAGS) -c $(PGMR) -p $(MCU) -b $(PGMR_COM_BAUD) -P $(PGMR_COM_PORT) \
		-U flash:v:$<:a -D

clean: 
	-rm *.o *.hex *.ass *.map *.c~ Makefile~

fuse:
	avrdude $(AVRDUDE_FLAGS) -c $(PGMR) -p $(MCU) -b $(PGMR_COM_BAUD) -P $(PGMR_COM_PORT) \
	-U lfuse:w:0X$(LFUSE):m \
	-U hfuse:w:0X$(HFUSE):m \
	-U efuse:w:0X$(EFUSE):m \
	-U lock:w:0X$(LOCK):m 

