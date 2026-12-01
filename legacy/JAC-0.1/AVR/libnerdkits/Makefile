	#
	# compile all c source and insert objects into a library file (libNerdkit.a)
	#
	all: $(patsubst %.c,%.o,$(wildcard *.c))

	%.o: %.c %.h
		#avr-gcc -g -O0 -c -Wall -mmcu=atmega168 $< -o $@
		avr-gcc -g -O0 -c -Wall -mmcu=atmega328p $< -o $@

		avr-ar rcsv libNerdKit.a $@

	clean: 
		-rm *.o
