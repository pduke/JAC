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

	APP_BAUD=115200L
	#APP_BAUD=38400L
	#APP_BAUD=9600L

	#	external crystal and preserve eeprom on chip erase, no brown out
	# ATmega328P
	LFUSE = F7
	HFUSE = D4
	EFUSE = FD
	LOCK = FF

	#	internal 8mhz and preserve eeprom on chip erase
	# ATmega328P
	#LFUSE = E2
	#HFUSE = D4
	#EFUSE = FD
	#LOCK = FF

	all: $(patsubst %.c,%.pgm,$(wildcard *.c))

	program: $(patsubst %.c,%.pgm,$(wildcard *.c))

	compile: $(patsubst %.c,%.hex,$(wildcard *.c))

	.SECONDARY:

	%.o: %.c ../libnerdkits/libNerdKit.a ../libNoter/libNoter.a Makefile
		avr-gcc -g -Os -Wall -mmcu=$(MCU) -mcall-prologues \
			-Wl,-u,vfprintf -lprintf_flt -Wl,-u,vfscanf -lscanf_flt -lm \
			-I/home/paul/AVR \
			-Wl,-Map=$@.map \
			$< -o $@ ../libnerdkits/libNerdKit.a ../libNoter/libNoter.a \
			-DF_CPU=$(F_CPU) -DBAUD=$(APP_BAUD)  
	
	%.ass: %.o
		avr-objdump -S -d $< > $@
	
	%.hex: %.o %.ass
		avr-objcopy -j .text -j .data -O ihex $< $@
		avr-size -A $(*F).hex 

	%.pgm: %.hex
		avrdude -C ../libnerdkits/avrdude.rs -c NANOISP -p $(MCU) -b $(PGMR_COM_BAUD) -P $(PGMR_COM_PORT) \
			-U flash:w:$<:a

	clean: 
		-rm *.o *.hex *.ass *.map *.c~ Makefile~

	fuse:
		avrdude -C ../libnerdkits/avrdude.rs -c NANOISP -p $(MCU) -b $(PGMR_COM_BAUD) -P $(PGMR_COM_PORT) -e \
		-U lfuse:w:0X$(LFUSE):m \
		-U hfuse:w:0X$(HFUSE):m \
		-U efuse:w:0X$(EFUSE):m \
		-U lock:w:0X$(LOCK):m 

