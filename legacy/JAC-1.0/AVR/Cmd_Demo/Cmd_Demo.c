// Noter's command processor example.
//		All this command stuff is overkill for a simple little program like this but
//		it will have much greater utility in more complex applications. It is rather large
//		thus better suited for the ATmega328.
//
// Cmd_Demo.c (v1.2)
//	Process commands to alter the state of a LED
//

#include <avr/io.h>
#include <avr/pgmspace.h>
#include <avr/interrupt.h>
#include <stdio.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <avr/eeprom.h>

#include <libNoter/lcd_Noter_4_bit.h>

#include "../libnerdkits/uart.h"

// define ring buffers for serial data
#define Q_SIZE 64
#define Q_MASK 63
volatile uint8_t r_buff[Q_SIZE];
volatile uint8_t r_in = 0;
volatile uint8_t r_out = 0;
volatile bool eol_flag = false;
volatile uint8_t w_buff[Q_SIZE];
volatile uint8_t w_in = 0;
volatile uint8_t w_out = 0;
volatile uart_echo = true;
// command definition
#define INFO          1
#define ON						2
#define OFF						3
#define BLINK					4
#define INCREMENT			5
#define UP						6
#define DOWN					7
#define AUTO					8
#define LOAD					9
#define SAVE					10
#define RESET					11
#define DEBUG					12
#define HELP					13
char *valid_cmds = "_info:1,_on:2,_off:3,_blink:4,_increment:5,_>:6,_<:7,_auto:8,_load:9_save:10,_reset:11,_debug:12,_help:13";
char tmp_valid_cmds[sizeof(valid_cmds)];
#define COMMAND_MAX_LENGTH 20
char command[COMMAND_MAX_LENGTH];
char tmp_command[COMMAND_MAX_LENGTH + 2];
#define OPERAND_MAX_LENGTH 10
char operand[OPERAND_MAX_LENGTH + 1];

// file streams and helper macros for lcd and PC
FILE lcd_stream;
#define lprintf(...) fprintf(&lcd_stream, __VA_ARGS__);
#define lprintf_P(...) fprintf_P(&lcd_stream, __VA_ARGS__);
FILE uart_stream;
#define uprintf(...) fprintf(&uart_stream, __VA_ARGS__);flush_serial();
#define uprintf_P(...) fprintf_P(&uart_stream, __VA_ARGS__);flush_serial();

// pin I/O helper macros
//
#define INPUT2(port,pin) DDR ## port &= ~_BV(pin) 
#define OUTPUT2(port,pin) DDR ## port |= _BV(pin) 
#define CLEAR2(port,pin) PORT ## port &= ~_BV(pin) 
#define SET2(port,pin) PORT ## port |= _BV(pin) 
#define TOGGLE2(port,pin) PORT ## port ^= _BV(pin) 
#define READ2(port,pin) ((PIN ## port & _BV(pin))?1:0)
#define STATE2(port,pin) ((DDR ## port & _BV(pin))?1:0)
#define PIN_NAME2(port,pin) PIN_NAME3(P ## port ## pin)
#define PIN_NAME3(name) #name
//
#define INPUT(x) INPUT2(x) 
#define OUTPUT(x) OUTPUT2(x)
#define CLEAR(x) CLEAR2(x)
#define SET(x) SET2(x)
#define TOGGLE(x) TOGGLE2(x)
#define READ(x) READ2(x)
#define STATE(x) STATE2(x)
#define PULLUP_ON(x) INPUT2(x); SET2(x)
#define PULLUP_OFF(x) INPUT2(x); CLEAR2(x)
#define PIN_NAME(x) PIN_NAME2(x)

// define pin
//#define LED		B,1
//#define LED		B,5 // SCK, Arduino D13
#define LED		C,5

// LED states
#define LED_ON			1
#define LED_OFF			2
#define LED_BLINK		3

// blink rate ms limits
#define MIN_BLINK				1
#define MAX_BLINK				5000
#define MIN_INCREMENT		10
#define MAX_INCREMENT		500

// store ms for blink
uint16_t blink_ms;

// format of eeprom data
struct EEPROM_VALUES {
	uint8_t							version;
	volatile uint8_t		state;
	uint16_t						blink_ms;
	uint16_t						increment_ms;
	bool								auto_start;
	bool								debug;
} eeprom_values;
#define EEPROM_VALUES_ADDR 0

// write byte to serial port
void uart_writeB(char data) {
	while ((UCSR0A & (1<<UDRE0))==0);	// wait for empty transmit buffer
	UDR0 = data;	// send
}

// empty write buffer
void flush_serial(void){
	while (w_out != w_in){
		uart_writeB(w_buff[w_out++]);
		w_out &= Q_MASK;
	}
}

// write to buffer
void write_serial(char data){
	w_buff[w_in++] = data;
	w_in &= Q_MASK;
	if(w_in == w_out){
		uart_writeB(w_buff[w_out++]);
		w_out &= Q_MASK;
		flush_serial();
	}
}

// support stdio stream
int uart_fputchar(char data, FILE *stream) {
	write_serial(data);
	return 0;
}

// UART received data interrupt routine
// will put incoming character into ring buffer
ISR(USART_RX_vect, ISR_BLOCK){
	char data;
	data = UDR0;														// read character
	if ((data == 0x08)||(data == 0x7F)) {		// got a backspace or delete?
		if(r_in != r_out) {										// data in buffer?
			if(r_in == 0) {
				r_in = Q_MASK;										// unwrap to end of buffer
			} else {
				r_in -= 1;												// just backup one
			}
			write_serial(0x08);									// backup
			write_serial(' ');									// blank
			write_serial(0x08);									// backup again
		}
	} else {
		if (data == 0x0D) {										// got a cr?
			data = 0x00;												// terminate string
			eol_flag = true;										// set end of line flag
			write_serial(0x0D);									// send CR
			write_serial(0x0A);									// send LF
		} else {
			if(uart_echo) write_serial(data);		// echo character
		}
		r_buff[r_in++] = data;								// store character
		r_in &= Q_MASK;												// wrap pointer if end
		if((data=='>')||(data=='<')){					// don't wait for a cr on instant commands
			eol_flag = true;
			write_serial(0x0A);
			r_buff[r_in++] = 0x00;
			r_in &= Q_MASK;
		}
	}
}

// read byte from serial port
// 	note:
// 	the ring buffer is filled by the usart interrupt routine and
// 	whenever the index's don't match there is data in the buffer.
// 	Othewise hang and wait for data. No flow control is used so
// 	the buffer must be large enough to handle incoming data or
// 	it will wrap and overwrite. 
uint8_t uart_read_q(void){
	uint8_t data;
	while(r_out == r_in);						// wait for data
	data = r_buff[r_out++];					// get byte
	r_out &= Q_MASK;								// wrap pointer if end
	return(data);										// return byte
}

bool uart_get_as_string(char* str, int size){
	char *ptr;
	int len = 0;
	ptr = str;
	while((r_out != r_in)&&(len < (size-1))){								// get all data in que
		*ptr++ = uart_read_q();
		len++;
	}
	*ptr = 0x00;
	if(ptr==str) return(false);
	return(true);
}

// eol_flag set? get string from ring buffer
bool uart_get_string(char* str, int size){
	bool hit_char = false;
	char *ptr;
	int len = 0;
	ptr = str;
	if (eol_flag) {													// eol_flag - carriage return received?
		eol_flag = false;											// reset flag
		while ((*ptr = uart_read_q())) {			// get data until null
			if((*ptr > 64) && (*ptr < 91)) {
				*ptr += 32;												// make lower case
			}
			if(*ptr != ' ') hit_char = true;		// trim leading spaces
			if((len++ < size) && (hit_char)) {	// still room in the target string?
				ptr++;														// bump pointer to next character
			} else {
				*ptr = 0x00;
			}
		}
		return(true);
	} else {
		return(false);
	}
}

// get specific operand from command line
void get_operand(int op){
	int i;
	char *opc = NULL;
	strcpy(tmp_command, command);							// strtok is destructive so use copy
	strtok(tmp_command, " ");									// skip command portion
	for(i=0;i<op;i++){
		opc = strtok(NULL, " ");								// get operand
		if(opc == NULL) break;									// not found
	}
	if(strlen(opc) < OPERAND_MAX_LENGTH){			// ignore characters beyond max length
		strcpy(operand, opc);
	} else {
		memcpy(operand, opc, OPERAND_MAX_LENGTH);
		operand[OPERAND_MAX_LENGTH] = 0x00;
	}
}

// count operands on command line
int operands(void){
	int i;
	strcpy(tmp_command, command);							// strtok is destructive so use copy
	strtok(tmp_command, " ");									// skip command portion
	for(i=0;strtok(NULL, " ") != NULL;i++);		// loop and count operands
	return i;
}

// test string for all numeric characters
bool is_numeric(char *op){
	int i;
	for(i=0;i < strlen(op);i++){
		if(!isdigit(op[i])) return false;
	}
	return true;
}

// check if the command is found in the valid_cmds list
bool is_valid(void){
	bool valid_command = true;
	char *cmd_start;
	char *op_start;
	tmp_command[0] = '_';
	strcpy(&tmp_command[1], command);							// put an underscore in front of command
	op_start = strpbrk(tmp_command, " ");
	if(op_start != NULL) *op_start = 0x00;				// ignore operands for command lookup
	cmd_start = strstr(valid_cmds, tmp_command);	// is it in valid_cmds?
	if((cmd_start == NULL) 
		||(strpbrk(command, ",_:") != NULL)) {			// special chars are not allowed
		valid_command = false;	
	}
	return(valid_command);
}

// ensure the command is not valid more than once in the valid_cmds list
bool is_ambigous(void){
	char *cmd_start;
	char *op_start;
	int i = 0;
	tmp_command[0] = '_';
	strcpy(&tmp_command[1], command);											// put an underscore in front of command
	op_start = strpbrk(tmp_command, " ");
	if(op_start != NULL) *op_start = 0x00;								// ignore operands for command lookup
	cmd_start = valid_cmds;
	while((cmd_start = strstr(cmd_start, tmp_command))){	// is it in valid_cmds?
		i++;
		cmd_start++;																				// more than once?
	}
	if(i>1){
		return(true);
	} else {
		return(false);
	}	
}

// parse and return the case value for the command
int case_value(void){
	char *cmd_start;
	char *op_start;
	char *cmd_value;
	tmp_command[0] = '_';
	strcpy(&tmp_command[1], command);									// put an underscore in front of command
	strcpy(tmp_valid_cmds, valid_cmds);
	op_start = strpbrk(tmp_command, " ");
	if(op_start != NULL) *op_start = 0x00;						// ignore operands for command lookup
	cmd_start = strstr(tmp_valid_cmds, tmp_command);	// find it in valid_cmds?
	cmd_start = strtok(cmd_start, "_");								// valid command, parse integer for case
	strtok(cmd_start, ":");
	cmd_value = strtok(NULL, ":");
	return(strtol(cmd_value, NULL, 0));
}

void show_help(void){
	uprintf_P(PSTR("Command        Description\r\n"));
	uprintf_P(PSTR("-----------    ---------------------------------------------\r\n"));
	uprintf_P(PSTR("info           Display current parameters.\r\n"));
	uprintf_P(PSTR("on             Set LED on.\r\n"));
	uprintf_P(PSTR("off            Turn off LED.\r\n"));
	uprintf_P(PSTR("blink (n)      Toggle LED every n ms (n optional).\r\n                  (%d to %d).\r\n"), MIN_BLINK, MAX_BLINK);
	uprintf_P(PSTR("increment n    Increment value for instant commands.\r\n                  (%d to %d).\r\n"), MIN_INCREMENT, MAX_INCREMENT);
	uprintf_P(PSTR(">              Blink faster (instant command).\r\n"));
	uprintf_P(PSTR("<              Blink slower (instant command).\r\n"));
	uprintf_P(PSTR("auto n         Set auto start 1 (on) or 0 (off).\r\n"));
	uprintf_P(PSTR("load           Get parameters from eeprom.\r\n"));
	uprintf_P(PSTR("save           Write parameters to eeprom.\r\n"));
	uprintf_P(PSTR("reset          Reboot this application.\r\n"));
	uprintf_P(PSTR("debug n        Show additional information.\r\n                  1 (on) or 0 (off).\r\n"));
	uprintf_P(PSTR("help           Display this text.\r\n"));
}                                   

void show_info(void){
	uprintf_P(PSTR("Current configuration:\r\n"));
	uprintf_P(PSTR("----------------------    ----------------------------------\r\n"));
	uprintf_P(PSTR("eeprom version            %d\r\n"),			eeprom_values.version);
	uprintf_P(PSTR("state                     %d\r\n"),			eeprom_values.state);
	uprintf_P(PSTR("blink_ms                  %d\r\n"),			eeprom_values.blink_ms);
	uprintf_P(PSTR("increment_ms              %d\r\n"),			eeprom_values.increment_ms);
	uprintf_P(PSTR("auto_start                %d\r\n"),			eeprom_values.auto_start);
	uprintf_P(PSTR("debug                     %d\r\n"),			eeprom_values.debug);
}

volatile uint16_t ms_count;
// if blink enabled, toggle the LED on timer interrupt
ISR(TIMER1_COMPA_vect, ISR_BLOCK) {
	if(eeprom_values.state==LED_BLINK){
		if(++ms_count==eeprom_values.blink_ms){
			ms_count=0;
			TOGGLE(LED);
		}
	}
}

void (*reset_jump)(void);

/**********************************************************************/
int main() {

  // Start up the LCD //
	lcd_init(4, 20);
	lcd_cursor_blink(true);
	fdev_setup_stream(&lcd_stream, lcd_putchar, 0, _FDEV_SETUP_WRITE); 
	lcd_clear_and_home();
	fprintf_P(&lcd_stream, PSTR("Cmd_Demo"));

	// initialize serial IO
	uart_init();
	UCSR0A = 0;
	UBRR0L = (F_CPU/(16*BAUD))-1;	// F_CPU & BAUD defined in makefile
	UCSR0B |= _BV(RXCIE0);

	// setup uart stream
	fdev_setup_stream(&uart_stream, uart_fputchar, 0, _FDEV_SETUP_WRITE); 

	// retrieve parameters from eeprom
	eeprom_read_block(&eeprom_values,(void*)EEPROM_VALUES_ADDR,sizeof(eeprom_values));
	// initialize if raw
	if(eeprom_values.version != 2){
		eeprom_values.version = 2;
		eeprom_values.state = LED_BLINK;
		eeprom_values.blink_ms = 200;
		eeprom_values.increment_ms = 100;
		eeprom_values.auto_start = 1;
		eeprom_values.debug = 1;
		eeprom_write_block(&eeprom_values,(void*)EEPROM_VALUES_ADDR,sizeof(eeprom_values));
//		uprintf_P(PSTR("EEPROM initalized\r\n"));
	}

	// setup pins
	OUTPUT(LED);

	// setup timer1 for a 1ms interrupt
	TCCR1B = _BV(WGM12) | _BV(CS11);
	OCR1A = F_CPU/8/1000;	
	TIMSK1 |= _BV(OCIE1A);
//	if(eeprom_values.debug) uprintf_P(PSTR("* OCR1A = %d\r\n"), OCR1A);

	// auto start on?
	if(eeprom_values.auto_start){
		switch(eeprom_values.state){
			case LED_ON:
				SET(LED);
				break;
			case LED_OFF:
				CLEAR(LED);
				break;
			case LED_BLINK:
				SET(LED);
				ms_count = 0;
				break;
		}
	}

	// enable interrupts
	sei();


	// is a bluetooth device attached?
	uart_echo = false;
	lprintf_P(PSTR("\nAT"));
	uprintf_P(PSTR("AT"));
	_delay_ms(1010);
	if(uart_get_as_string(command, COMMAND_MAX_LENGTH)) {
		lprintf_P(PSTR("<%s>"), command);
		if(strcmp_P(command,PSTR("OK"))==0){
			lprintf_P(PSTR("\nAT+VERSION"));
			uprintf_P(PSTR("AT+VERSION"));
			_delay_ms(1010);
			if(uart_get_as_string(command, COMMAND_MAX_LENGTH)) {
				lprintf_P(PSTR("\n<%s>"), command);
			}
// AT+VERSION
// AT+NAMExxxxxx (20 char max)  AT+NAMECmdDemo
// AT+PINxxxx (4 digits)  AT+PIN9999
// AT+PN (no parity)
// AT+BAUDx
//	1 >> 1200 
//	2 >> 2400 
//	3 >> 4800 
//	4 >> 9600 (Default) 
//	5 >> 19200 
//	6 >> 38400 
//	7 >> 57600 
//	8 >> 115200 
//	9 >> 230400


		}
	}
	uart_echo = true;

	// identify
	uprintf_P(PSTR("\x1B[2J\r\nCommand Processing Demonstration\r\n\r\n"));
	show_help();	
	char prompt = '#';

	// common command error msgs
	const char *invalid_msg =					PSTR("? invalid command\r\n");
	const char *ambigous_msg =				PSTR("? ambigous command\r\n");
	const char *invalid_op_msg =			PSTR("? invalid operand\r\n");
	const char *numeric_op_msg =			PSTR("? operand must be numeric\r\n");
	const char *range_op_fmt =				PSTR("? operand must be %d to %d\r\n");
	int ioperand;
	write_serial(prompt);
	while (true) {
		// parse command
		if(uart_get_string(command, COMMAND_MAX_LENGTH)) {
			if(eeprom_values.debug){
				int i;
				uprintf_P(PSTR("command length = %d\r\n"), strlen(command));
				uprintf_P(PSTR("command = [%s]\r\n"), command);
				uprintf_P(PSTR("command = 0x"), command);
				for(i=0;i<strlen(command);i++){
					uprintf_P(PSTR("%02X"), command[i]);
				}
				uprintf_P(PSTR("\r\n"));
			}
			if(strlen(command) > 0){
				if(!is_valid()) {
					uprintf_P(invalid_msg);
				} else {
					if(is_ambigous()) {
						uprintf_P(ambigous_msg);
					} else {
						// process specific command
						switch(case_value()) {
							case INFO:
								if(operands() > 0){
									uprintf_P(invalid_op_msg);
									break;
								}
								show_info();
								break;
							case ON:
								if(operands() > 0){
									uprintf_P(invalid_op_msg);
									break;
								}
								eeprom_values.state=LED_ON;
								SET(LED);
								uprintf_P(PSTR("LED is ON.\r\n"));
								break;
							case OFF:
								if(operands() > 0){
									uprintf_P(invalid_op_msg);
									break;
								}
								eeprom_values.state=LED_OFF;
								CLEAR(LED);
								uprintf_P(PSTR("LED is OFF.\r\n"));
								break;
							case BLINK:
								// 1 operand optional
								if(operands() > 1){
									uprintf_P(invalid_op_msg);
									break;
								}
								if(operands() == 1){
									get_operand(1);
									if(!is_numeric(operand)){
										uprintf_P(numeric_op_msg);
										break;
									}
									ioperand = strtoul(operand, NULL, 0);
									if((ioperand < MIN_BLINK)||(ioperand > MAX_BLINK)){
										uprintf_P(range_op_fmt, MIN_BLINK, MAX_BLINK);
										break;
									}
									eeprom_values.blink_ms = ioperand;
								}
								eeprom_values.state=LED_BLINK;
								SET(LED);
								ms_count = 0;
								uprintf_P(PSTR("LED blink %d ms.\r\n"), eeprom_values.blink_ms);
								break;
							case SAVE:
								// no operands accepted for this command
								if(operands() > 0){
									uprintf_P(invalid_op_msg);
									break;
								}
								eeprom_write_block(&eeprom_values,(void*)EEPROM_VALUES_ADDR,sizeof(eeprom_values));
								uprintf_P(PSTR("Configuration saved to EEPROM.\r\n"));
								break;
							case LOAD:
								// no operands accepted for this command
								if(operands() > 0){
									uprintf_P(invalid_op_msg);
									break;
								}
								// retrieve parameters from eeprom
								eeprom_read_block(&eeprom_values,(void*)EEPROM_VALUES_ADDR,sizeof(eeprom_values));
								if(eeprom_values.state == LED_ON)
										SET(LED);
								else if(eeprom_values.state == LED_OFF)
										CLEAR(LED);
								else if(eeprom_values.state == LED_BLINK){
										SET(LED);
										ms_count = 0;
									}
								uprintf_P(PSTR("Configuration loaded from EEPROM.\r\n"));
								show_info();
								break;
							case INCREMENT:
								// 1 operand must be present
								if(operands() != 1){
									uprintf_P(invalid_op_msg);
									break;
								}
								get_operand(1);
								if(!is_numeric(operand)){
									uprintf_P(numeric_op_msg);
									break;
								}
								ioperand = strtoul(operand, NULL, 0);
								if((ioperand >= MIN_INCREMENT) && (ioperand <= MAX_INCREMENT)) {
									eeprom_values.increment_ms = ioperand;
									uprintf_P(PSTR("Increment = %d ms\r\n"), eeprom_values.increment_ms);
								} else {
									uprintf_P(range_op_fmt, MIN_INCREMENT, MAX_INCREMENT);
								}
								break;
							case UP:
								// no operands accepted for this command
								if(operands() > 0){
									uprintf_P(invalid_op_msg);
									break;
								}
								if(eeprom_values.blink_ms >= (MIN_BLINK + eeprom_values.increment_ms)) {
									eeprom_values.blink_ms -= eeprom_values.increment_ms;
								}
								SET(LED);
								ms_count = 0;
								uprintf_P(PSTR("Blink = %d ms\r\n"), eeprom_values.blink_ms);
								break;
							case DOWN:
								// no operands accepted for this command
								if(operands() > 0){
									uprintf_P(invalid_op_msg);
									break;
								}
								if(eeprom_values.blink_ms < (MAX_BLINK - eeprom_values.increment_ms)) {
									eeprom_values.blink_ms += eeprom_values.increment_ms;
								}
								SET(LED);
								ms_count = 0;
								uprintf_P(PSTR("Blink = %d ms\r\n"), eeprom_values.blink_ms);
								break;
							case AUTO:
								// 1 operand must be present
								if(operands() != 1){
									uprintf_P(invalid_op_msg);
									break;
								}
								get_operand(1);
								if(!is_numeric(operand)){
									uprintf_P(numeric_op_msg);
									break;
								}
								ioperand = strtoul(operand, NULL, 0);
								if((ioperand!=0) && (ioperand!=1)){
									uprintf_P(range_op_fmt, 0, 1);
									break;
								}
								eeprom_values.auto_start = ioperand;
								uprintf_P(PSTR("Autostart = %d\r\n"), eeprom_values.auto_start);
								break;
							case RESET:
								// no operands accepted for this command
								if(operands() > 0){
									uprintf_P(invalid_op_msg);
									break;
								}
								CLEAR(LED);
								INPUT(LED);
								reset_jump();
								break;
							case DEBUG:
								// 1 operand must be present
								if(operands() != 1){
									uprintf_P(invalid_op_msg);
									break;
								}
								get_operand(1);
								if(!is_numeric(operand)){
									uprintf_P(numeric_op_msg);
									break;
								}
								ioperand = strtoul(operand, NULL, 0);
								if((ioperand!=0) && (ioperand!=1)){
									uprintf_P(range_op_fmt, 0, 1);
									break;
								}
								eeprom_values.debug = ioperand;
								uprintf_P(PSTR("Debug = %d\r\n"), eeprom_values.debug);
								break;
							case HELP:
								// no operands needed for help
								// just ignore them if present
								show_help();
								break;
							default:
								uprintf_P(PSTR("!!! case error\r\n"));
								break;
						}
					}
				}
			}
			write_serial(prompt);
		}
		// send any characters waiting in serial write buffer
		flush_serial();
	}
}


