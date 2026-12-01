PGMR_COM_PORT=/dev/ttyUSB0
#PGMR_COM_BAUD=115200
PGMR_COM_BAUD=38400

MCU=atmega328p
#MCU=atmega168
#MCU=attiny85

#F_CPU=22118400UL
#F_CPU=20000000UL
F_CPU=18432000UL
#F_CPU=14745600UL
#F_CPU=8000000UL

#PGM_BAUD=38400L
PGM_BAUD=115200L

#	external crystal and preserve eeprom on chip erase
# ATmega328P
LFUSE = F7
HFUSE = D1
EFUSE = FD
LOCK = EF

#all: $(patsubst %.c,%.pgm,$(wildcard *.c))

#compile: $(patsubst %.c,%.hex,$(wildcard *.c))

all: BT_Thermostat.pgm

compile: BT_Thermostat.hex

debug: DEBUG = -DDEBUG
debug: BT_Thermostat.pgm

.SECONDARY:

%.o: %.c Makefile $(wildcard ../libNoter/*.h) $(wildcard ../libNoter/*.a)
	avr-gcc -g -Os -Wall -mmcu=$(MCU) -mcall-prologues \
		-I ../ -std=c99 \
		-ffunction-sections \
		-Wl,-u,vfprintf -lprintf_flt -Wl,-u,vfscanf -lscanf_flt -lm \
		-Wl,--relax,--gc-sections \
		-Wl,-Map=$@.map -MMD -MP -MF $@.d \
		-Wl,-Map=$@.map \
			$< -o $@ ../libnerdkits/libNerdKit.a ../libNoter/libNoter.a \
		-DF_CPU=$(F_CPU) -DBAUD=$(PGM_BAUD) $(DEBUG)
	
%.ass: %.o
	avr-objdump -S -d $< > $@
	
%.hex: %.o %.ass
	avr-objcopy -j .text -j .data -O ihex $< $@
	avr-size -A $(*F).hex 

%.pgm: %.hex
	avrdude -C ../libnerdkits/avrdude.rs -c NANOISP -p $(MCU) -b $(PGMR_COM_BAUD) -P $(PGMR_COM_PORT) \
		-U flash:w:$<:a

clean: 
	-rm *.o *.hex *.ass

fuse:
	avrdude -C ../libnerdkits/avrdude.rs -c NANOISP -p $(MCU) -b $(PGMR_COM_BAUD) -P $(PGMR_COM_PORT) \
	-e \
	-U lfuse:w:0X$(LFUSE):m \
	-U hfuse:w:0X$(HFUSE):m \
	-U efuse:w:0X$(EFUSE):m \
	-U lock:w:0X$(LOCK):m 

