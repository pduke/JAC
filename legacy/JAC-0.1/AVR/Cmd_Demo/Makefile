PGMR_COM_PORT=/dev/ttyUSB0
#PGMR_COM_BAUD=115200
PGMR_COM_BAUD=38400

MCU=atmega328p
#MCU=atmega168
#MCU=attiny85

#F_CPU=20000000UL
#F_CPU=18432000UL
#F_CPU=16000000UL
F_CPU=14745600UL
#F_CPU=8000000UL

PGM_BAUD=115200L
#PGM_BAUD=38400L
#PGM_BAUD=9600L

all: $(patsubst %.c,%.pgm,$(wildcard *.c))

compile: $(patsubst %.c,%.hex,$(wildcard *.c))

.SECONDARY:

%.o: %.c ../libnerdkits/libNerdKit.a Makefile
	avr-gcc -g -Os -Wall -mmcu=$(MCU) -mcall-prologues \
		-Wl,-u,vfprintf -lprintf_flt -Wl,-u,vfscanf -lscanf_flt -lm \
		-I/home/paul/AVR \
		-Wl,-Map=$@.map \
		$< -o $@ ../libnerdkits/libNerdKit.a \
		-DF_CPU=$(F_CPU) -DBAUD=$(PGM_BAUD)  
	
%.ass: %.o
	avr-objdump -S -d $< > $@
	
%.hex: %.o %.ass
	avr-objcopy -j .text -j .data -O ihex $< $@
	avr-size -A $(*F).hex 

%.pgm: %.hex
	avrdude -C ../libnerdkits/avrdude.rs -c AVRBOOT -p $(MCU) -b $(PGMR_COM_BAUD) -P $(PGMR_COM_PORT) \
		-U flash:w:$<:a

clean: 
	-rm *.o *.hex *.ass *.map *.c~ Makefile~
