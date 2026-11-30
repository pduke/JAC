PGMR=NANOISP
PGMR_COM_PORT=/dev/ttyUSB0
PGMR_COM_BAUD=38400
AVRDUDE_FLAGS=-C avrdude.rs

MCU=atmega328p
F_CPU=14745600UL
BAUD=115200L

#	external crystal, preserve eeprom on chip erase, no brown out
# ATmega328P
LFUSE = F7
HFUSE = D4
EFUSE = FF
LOCK = EF

all: JACdemo.pgm jsmn.h

clean: 
	-rm *.o *.hex *.ass *.map *.c~ Makefile~

fuse:
	avrdude $(AVRDUDE_FLAGS) -c $(PGMR) -p $(MCU) -b $(PGMR_COM_BAUD) -P $(PGMR_COM_PORT) \
	-U lfuse:w:0X$(LFUSE):m \
	-U hfuse:w:0X$(HFUSE):m \
	-U efuse:w:0X$(EFUSE):m \
	-U lock:w:0X$(LOCK):m 

.SECONDARY:

JACdemo.o: JACdemo.c jsmn.h Makefile jsmn.o
	avr-gcc -g -Os -Wall -mmcu=$(MCU) -mcall-prologues \
		$< -o $@ jsmn.o \
		-Wl,-u,vfprintf -lprintf_flt -Wl,-u,vfscanf -lscanf_flt -lm \
		-Wl,-Map=$@.map \
		-DF_CPU=$(F_CPU) -DBAUD=$(BAUD)  

jsmn.o: jsmn.c jsmn.h Makefile
	avr-gcc -g -Os -c -Wall -mmcu=$(MCU) $< -o $@

JACdemo.ass: JACdemo.o
	avr-objdump -S -d $< > $@
	
JACdemo.hex: JACdemo.o JACdemo.ass
	avr-objcopy -j .text -j .data -O ihex $< $@
	avr-size -A $@ 

JACdemo.pgm: JACdemo.hex
	avrdude $(AVRDUDE_FLAGS) -c $(PGMR) -p $(MCU) -b $(PGMR_COM_BAUD) -P $(PGMR_COM_PORT) \
		-U flash:w:$<:a

