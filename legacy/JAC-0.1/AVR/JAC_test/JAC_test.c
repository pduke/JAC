// JAC_test.c 1.0
//		Demonstrate the JSON Automation Console with a atmega328P,
//		bluetooth module, and RGB led.
//
//	Author Paul Duke, JSON.Console@gmail.com
//	Compiled with avr-gcc 4.6.2, Toolchain 3.4.1
//	Use JSMN parser for JSON objects - http://zserge.com/jsmn.html
//
// HC06 Bluetooth module commands:
// AT+VERSION
// AT+NAMExxxxxx (20 char max)		AT+NAMEJAC_Blinker
// AT+PINxxxx (4 digits)  				AT+PIN1234
// AT+PN (no parity)
// AT+BAUDx												AT+BAUD1
//	1 >> 1200 
//	2 >> 2400 
//	3 >> 4800 
//	4 >> 9600 (Default) 
//	5 >> 19200 
//	6 >> 38400 
//	7 >> 57600 
//	8 >> 115200 
//	9 >> 230400
//
//
#include <avr/io.h>
#include <avr/pgmspace.h>
#include <avr/interrupt.h>
#include <avr/eeprom.h>
#include <avr/sleep.h>
#include <util/delay.h>
#include <stdio.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include "jsmn.h"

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

// define LED pins
#define LED_PWR		C,2
#define LED_RED		C,1
#define LED_GREEN	C,3
#define LED_BLUE	C,0

#define JSON_ERROR_LED			B,1
#define JSON_ERROR_GND			B,2

// eeprom configuration data is loaded at startup
struct EEPROM_VALUES {
	uint8_t							version; 
	volatile bool								powerOn;
	volatile bool								redOn;
	volatile bool								greenOn;
	volatile bool								blueOn;
	volatile bool								allOn;
	volatile bool								blinking;
	volatile uint16_t						blinkMs;
} eeprom_values;
#define EEPROM_VALUES_ADDR 0

//
// functions and variables to handle serial I/O
//
// file stream and helper macros for serial port
FILE uart_stream;
#define uprintf(...) fprintf(&uart_stream, __VA_ARGS__);	flush_serial();
#define uprintf_P(...) fprintf_P(&uart_stream, __VA_ARGS__);flush_serial();
//
// define ring buffers for serial data
#define Q_SIZE 128		// must be power of 2
#define Q_MASK 127
volatile uint8_t r_buff[Q_SIZE];
volatile uint8_t r_in = 0;
volatile uint8_t r_out = 0;
volatile uint8_t w_buff[Q_SIZE];
volatile uint8_t w_in = 0;
volatile uint8_t w_out = 0;
//
// write byte to serial port
void uart_writeB(char data) {
	while ((UCSR0A & (1<<UDRE0))==0);	// wait for empty transmit buffer
	UDR0 = data;	// send
}
//
// empty write buffer
void flush_serial(void){
	while (w_out != w_in){
		uart_writeB(w_buff[w_out++]);
		w_out &= Q_MASK;
	}
}
//
// write to buffer
void write_serial(char data){
	w_buff[w_in++] = data;
	w_in &= Q_MASK;
	if(w_in == w_out){
		uart_writeB(w_buff[w_out++]);
		w_out &= Q_MASK;
	}
}
//
// support stdio stream
int uart_fputchar(char data, FILE *stream) {
	write_serial(data);
	return 0;
}
//
// UART received data interrupt routine
// will put incoming character into ring buffer
ISR(USART_RX_vect, ISR_BLOCK){
	r_buff[r_in++] = UDR0;								// store character
	r_in &= Q_MASK;												// wrap pointer if end
}
//
// initialize serial I/O
void serial_init(){
  // enable uart RX and TX
  UCSR0B = (1<<RXEN0)|(1<<TXEN0);
  // set 8N1 frame format
  UCSR0C = (1<<UCSZ01)|(1<<UCSZ00);
  // set baud rate
  UBRR0H = 0;
	UCSR0A = 0;
	UBRR0L = (F_CPU/(16*BAUD))-1;	// F_CPU & BAUD defined in makefile
	UCSR0B |= _BV(RXCIE0);
	// setup uart stream
	fdev_setup_stream(&uart_stream, uart_fputchar, 0, _FDEV_SETUP_WRITE); 
}

//
// functions and variables for timer1 interrupt to control LEDs
volatile uint16_t ms_count=0;
volatile uint8_t led_count=0;
// 
void ledAllOff(){
	CLEAR(LED_PWR);
	CLEAR(LED_RED);
	CLEAR(LED_GREEN);
	CLEAR(LED_BLUE);
}
//
void ledAllOn(){
	SET(LED_PWR);
	CLEAR(LED_RED);
	CLEAR(LED_GREEN);
	CLEAR(LED_BLUE);
}
//
void ledRedOn(){
	SET(LED_PWR);
	CLEAR(LED_RED);
	SET(LED_GREEN);
	SET(LED_BLUE);
}
//
void ledGreenOn(){
	SET(LED_PWR);
	SET(LED_RED);
	CLEAR(LED_GREEN);
	SET(LED_BLUE);
}
//
void ledBlueOn(){
	SET(LED_PWR);
	SET(LED_RED);
	SET(LED_GREEN);
	CLEAR(LED_BLUE);
}
//
void ledRedToggle(){
	SET(LED_PWR);
	TOGGLE(LED_RED);
	SET(LED_GREEN);
	SET(LED_BLUE);
}
//
void ledGreenToggle(){
	SET(LED_PWR);
	SET(LED_RED);
	TOGGLE(LED_GREEN);
	SET(LED_BLUE);
}
//
void ledBlueToggle(){
	SET(LED_PWR);
	SET(LED_RED);
	SET(LED_GREEN);
	TOGGLE(LED_BLUE);
}
//
// timer1 switches power and led states
// depending on settings
ISR(TIMER1_COMPA_vect, ISR_BLOCK) {
	if(eeprom_values.powerOn){
		if(eeprom_values.blinking){
			if(++ms_count==eeprom_values.blinkMs){
				if(eeprom_values.redOn
					||(eeprom_values.allOn&&led_count==0)
					||(eeprom_values.allOn&&led_count==1))
						ledRedToggle();
				if(eeprom_values.greenOn
					||(eeprom_values.allOn&&led_count==2)
					||(eeprom_values.allOn&&led_count==3))
						ledGreenToggle();
				if(eeprom_values.blueOn
					||(eeprom_values.allOn&&led_count==4)
					||(eeprom_values.allOn&&led_count==5))
						ledBlueToggle(); 
				if(++led_count==6)led_count=0;
				ms_count=0;
			}
		}else{
			if(eeprom_values.allOn) ledAllOn();
			if(eeprom_values.redOn) ledRedOn();
			if(eeprom_values.greenOn) ledGreenOn();
			if(eeprom_values.blueOn) ledBlueOn();
			ms_count=0;
		}
	}else{
		ledAllOff();
		ms_count=0;
  }
}
//
// timer1 is enabled/setup when power is turned on and
// disabled when power goes off.
void applyPowerSetting(){
	if(eeprom_values.powerOn){
		ms_count = 0;
		PRR &= ~_BV(PRTIM1); // enable timer1
		// setup timer1 for a ~1ms interrupt
		TCCR1B = _BV(WGM12) | _BV(CS11);
		OCR1A = F_CPU/8/1000;	
		TIMSK1 |= _BV(OCIE1A);
	} else {
		PRR |= _BV(PRTIM1); // disable timer1
		TCCR1B = 0;
		ledAllOff();	
	}
}

// JSON functions, definitions, and variables for communication
// with JAC (JSON Automation Console). Each JSON object, sent
// or received, is terminated with a newline character.
// Examples are used in this program.
//
// <-- JSON sent to JAC to for console display.
// --> JSON received from JAC typcally from user interaction.
//
// EXE identifies the command operand for JAC
#define strEXE PSTR("EXE")
//
// Must be able to hold the longest JSON object string
#define JSON_OBJECT_BUFFER_LENGTH 50
//
// blank will clear the console screen.
// <-- {"EXE":"BLANK"}
#define strBLANK PSTR("BLANK")
//
// JAC requests redraw of the console screen as needed
// --> {"EXE":"SCREEN"}
#define strSCREEN PSTR("SCREEN")
//
// Toast is used to tell JAC to display a popup message
// <-- {"EXE":"TOAST", "TEXT":"This is a sample message."}
#define strTOAST PSTR("TOAST")
#define strTEXT PSTR("TEXT")
//
// Add some vertical space between screen elements, height in pixels
// <-- {"EXE":"ADDSPACE", "HEIGHT":"10"}
#define strADDSPACE PSTR("ADDSPACE")
#define strHEIGHT PSTR("HEIGHT")
//
// Add vertical space but fill to create a line
// <-- {"EXE":"ADDLINE", "HEIGHT":"5"}
#define strADDLINE PSTR("ADDLINE")
#define strHEIGHT PSTR("HEIGHT")
//
// Simply advance to the next line
// <-- {"EXE":"NEWLINE"}
#define strNEWLINE PSTR("NEWLINE")
//
// Add text for title or lable
// <-- {"EXE":"ADDTEXT", "TEXT":"JAC Demo", "GRAVITY":"CENTER",
//				"WEIGHT":"1.0", "SIZE":"LARGE"}
#define strADDTEXT PSTR("ADDTEXT")
#define strTEXT PSTR("TEXT")
#define strGRAVITY PSTR("GRAVITY")	// alignment
#define			strLEFT PSTR("LEFT")
#define			strCENTER PSTR("CENTER")
#define			strRIGHT PSTR("RIGHT")
#define strWEIGHT PSTR("WEIGHT")		// requested column width as percent/100
#define strSIZE PSTR("SIZE")					// relative font size
#define			strSMALL PSTR("SMALL")
#define			strMEDIUM PSTR("MEDIUM")
#define			strLARGE PSTR("LARGE")
//
// Add an ON/OFF switch
// <-- {"EXE":"ADDSWITCH", "ID":"1", "TEXT":"", "GRAVITY":"RIGHT",
//				"WEIGHT":"0.0", "SIZE":"LARGE", "STATE":"OFF"}
#define strADDSWITCH PSTR("ADDSWITCH")
#define strID PSTR("ID")						// must uniquely identify each interactive element
#define strTEXT PSTR("TEXT")
#define strGRAVITY PSTR("GRAVITY")
#define			strLEFT PSTR("LEFT")
#define			strCENTER PSTR("CENTER")
#define			strRIGHT PSTR("RIGHT")
#define strWEIGHT PSTR("WEIGHT")
#define strSIZE PSTR("SIZE")	
#define			strSMALL PSTR("SMALL")
#define			strMEDIUM PSTR("MEDIUM")
#define			strLARGE PSTR("LARGE")
#define strSTATE PSTR("STATE")
#define			strON PSTR("ON")
#define			strOFF PSTR("OFF")
//
// JSON object received when switch is toggled by user
// --> {"EXE":"ACTION", "ID":"1", "STATE":"ON"}
#define strACTION PSTR("ACTION")
#define strID PSTR("ID")
#define strSTATE PSTR("STATE")
#define			strON PSTR("ON")
#define			strOFF PSTR("OFF")
//
// Add a CheckBox
// <-- {"EXE":"ADDCHECK", "ID":"2", "TEXT":"", "GRAVITY":"RIGHT",
//				"WEIGHT":"0.0", "SIZE":"LARGE", "CHECKED":"NO"}
#define strADDCHECK PSTR("ADDCHECK")
#define strID PSTR("ID")
#define strTEXT PSTR("TEXT")
#define strGRAVITY PSTR("GRAVITY")
#define			strLEFT PSTR("LEFT")
#define			strCENTER PSTR("CENTER")
#define			strRIGHT PSTR("RIGHT")
#define strWEIGHT PSTR("WEIGHT")
#define strSIZE PSTR("SIZE")	
#define			strSMALL PSTR("SMALL")
#define			strMEDIUM PSTR("MEDIUM")
#define			strLARGE PSTR("LARGE")
#define strCHECKED PSTR("CHECKED")
#define			strYES PSTR("YES")
#define			strNO PSTR("NO")
//
// JSON object returned when checked by user
// --> {"EXE":"ACTION", "ID":"2", "CHECKED":"YES"}
#define strACTION PSTR("ACTION")
#define strID PSTR("ID")
#define strCHECKED PSTR("CHECKED")
#define			strYES PSTR("YES")
#define			strNO PSTR("NO")
///
// Add a single line EditText field
// <-- {"EXE":"ADDEDIT", "ID":"3", "TEXT":"10", "GRAVITY":"RIGHT",
//				"WEIGHT":"0.0", "SIZE":"LARGE", "LENGTH":"3", "TYPE":"INTEGER"}
#define strADDEDIT PSTR("ADDEDIT")
#define strID PSTR("ID")
#define strTEXT PSTR("TEXT")
#define strGRAVITY PSTR("GRAVITY")
#define			strLEFT PSTR("LEFT")
#define			strCENTER PSTR("CENTER")
#define			strRIGHT PSTR("RIGHT")
#define strWEIGHT PSTR("WEIGHT")
#define strSIZE PSTR("SIZE")	
#define			strSMALL PSTR("SMALL")
#define			strMEDIUM PSTR("MEDIUM")
#define			strLARGE PSTR("LARGE")
#define strLENGTH PSTR("LENGTH") // max length in charJSON_IN_BUFFER_LENGTHacters
#define strTYPE PSTR("TYPE")		// specifies type of text allowed
#define			strTEXT_NORMAL PSTR("TEXT_NORMAL")
#define			strTEXT_UPPER PSTR("TEXT_UPPER")
#define			strINTEGER PSTR("INTEGER")
#define			strSIGNED_INTEGER PSTR("SIGNED_INTEGER")
#define			strDECIMAL PSTR("DECIMAL")
#define			strSIGNED_DECIMAL PSTR("SIGNED_DECIMAL")
//
// get the text from an EditText field
// <-- {"EXE":"GETEDIT", "ID":"3"}
#define strGETEDIT PSTR("GETEDIT")
#define strID PSTR("ID")
//
// replace text in an EditText field
// <-- {"EXE":"SETEDIT", "ID":"3", "TEXT":"1"}
#define strSETEDIT PSTR("SETEDIT")
#define strID PSTR("ID")
#define strTEXT PSTR("TEXT")
//
// Text is not automatically sent by JAC while
// user is entering new values. Best to use a button
// user can click when done entering value(s) and then
// get the text as above and wait for reciept of 
// JSON object with new value. The following is 
// returned by JAC after a GETEDIT request.
// --> {"EXE":"ACTION", "ID":"3", "TEXT":"11"}
#define strACTION PSTR("ACTION")
#define strID PSTR("ID")
#define strTEXT PSTR("TEXT")
//
// Add a Button
// <-- {"EXE":"ADDBUTTON", "ID":"4", "TEXT":"SET", "WEIGHT":"0.0", "SIZE":"SMALL"}
#define strADDBUTTON PSTR("ADDBUTTON")
#define strID PSTR("ID")
#define strTEXT PSTR("TEXT")
#define strWEIGHT PSTR("WEIGHT")
#define strSIZE PSTR("SIZE")	
#define			strSMALL PSTR("SMALL")
#define			strMEDIUM PSTR("MEDIUM")
#define			strLARGE PSTR("LARGE")
//
// JSON object returned when button clicked by user
// --> {"EXE":"ACTION", "ID":"4", "CLICKED":"YES"}
#define strACTION PSTR("ACTION")
#define strID PSTR("ID")
#define strCLICKED PSTR("CLICKED")
#define			strYES PSTR("YES")
#define			strNO PSTR("NO")
//
// Add a SeekBar
// <-- {"EXE":"ADDSEEK", "ID":"5", "WEIGHT":"1.0", "LEVEL":"16", "MAX":"50"}
#define strADDSEEK PSTR("ADDSEEK")
#define strID PSTR("ID")
#define strWEIGHT PSTR("WEIGHT")
#define strLEVEL PSTR("LEVEL")
#define strMAX PSTR("MAX")
//
// set the current level for a SeekBar
// <-- {"EXE":"SETSEEK", "ID":"5", "LEVEL":"1"}
#define strSETSEEK PSTR("SETSEEK")
#define strID PSTR("ID")
#define strLEVEL PSTR("LEVEL")
//
// get the current level from a SeekBar
// <-- {"EXE":"GETSEEK", "ID":"5"}
#define strGETSEEK PSTR("GETSEEK")
#define strID PSTR("ID")
// JSON object returned from SeekBar when moved by user or GETSEEK
// --> {"EXE":"ACTION", "ID":"5", "CLICKED":"YES"}
#define strACTION PSTR("ACTION")
#define strID PSTR("ID")
#define strLEVEL PSTR("LEVEL")
//
// Begin a group of radio buttons
// --> {"EXE":"RADIOGROUP", "ORIENTATION":"HORIZONTAL"}
#define strRADIOGROUP PSTR("RADIOGROUP")
#define strORIENTATION PSTR("ORIENTATION")
#define			strHORIZONTAL PSTR("HORIZONTAL")
#define			strVERTICAL PSTR("VERTICAL")
//
// Add a RadioButton to the group
// <-- {"EXE":"ADDRADIOBUTTON", "ID":"10", "TEXT":"Red",
//				"WEIGHT":"0.25", "SIZE":"MEDIUM", "SELECTED":"NO"}
#define strADDRADIOBUTTON PSTR("ADDRADIOBUTTON")
#define strID PSTR("ID")
#define strTEXT PSTR("TEXT")
#define strWEIGHT PSTR("WEIGHT")
#define strSIZE PSTR("SIZE")	
#define			strSMALL PSTR("SMALL")
#define			strMEDIUM PSTR("MEDIUM")
#define			strLARGE PSTR("LARGE")
#define strSELECTED PSTR("SELECTED")
#define			strYES PSTR("YES")
#define			strNO PSTR("NO")
//
// JSON object returned when RadioButton selected by user
// --> {"EXE":"ACTION", "ID":"10", "CHECKED":"YES"}
#define strACTION PSTR("ACTION")
#define strID PSTR("ID")
#define strSELECTED PSTR("SELECTED")
#define			strYES PSTR("YES")
#define			strNO PSTR("NO")
//
// null string for text fields
#define strNULL_TEXT PSTR("")
//
// JSON outbound object buffer, must be large enough to hold entire object string
char json_string[JSON_OBJECT_BUFFER_LENGTH];
//
// helper for JSMN, put string terminators in buffer
void jsMakeStrings(jsmntok_t *jt, char *jsonBuffer){
	int i = 0;
	while(jt[i++].type){
		jsonBuffer[jt[i].end]=0x00;	// null terminator at end of string
	}
}
//
// helper for JSMN, look for duplicate fields in buffer
// this could occur if a newline was missing or corrupt
bool duplicates(jsmntok_t *jt, char *jsonBuffer){
	int i = 1;
	int j = 0;
	while(jt[i].type){
		j=i+2;
		while(jt[j].type){
			if(strcmp(&jsonBuffer[jt[i].start], &jsonBuffer[jt[j].start])==0){
				return true;
			}
			j+=2;
		}
		i+=2;
	}
	return false;
}
//
// helper for JSMN, given name return value for JSON pair
char *jsGetValue_P(char *jsonBuffer, jsmntok_t *jt, PGM_P name){
	int i = 1;
	while(jt[i].type){
		if(strcmp_P(&jsonBuffer[jt[i].start], name)==0){
			break;
		}
		i+=2;
	}
	return(&jsonBuffer[jt[i+1].start]);
}
//
// JSON object builder utility routines
// 
// opening JSON pair, first pair in object
void json_pair_first(PGM_P name, PGM_P value){
	uprintf_P(PSTR("{"));
	uprintf_P(PSTR("\"%s\""), strcpy_P(json_string, name));
	uprintf_P(PSTR(":"));
	uprintf_P(PSTR("\"%s\""), strcpy_P(json_string, value));
}
//
// add pair with flash string value
void json_pair_nexts(PGM_P name, PGM_P value){
	uprintf_P(PSTR(","));
	uprintf_P(PSTR("\"%s\""), strcpy_P(json_string, name));
	uprintf_P(PSTR(":"));
	uprintf_P(PSTR("\"%s\""), strcpy_P(json_string, value));
}
//
// add pair with ram string value
void json_pair_nextsc(PGM_P name, char* value){
	uprintf_P(PSTR(","));
	uprintf_P(PSTR("\"%s\""), strcpy_P(json_string, name));
	uprintf_P(PSTR(":"));
	uprintf_P(PSTR("\"%s\""), value);
}
//
// add pair with ram integer value
void json_pair_nexti(PGM_P name, uint16_t value){
	uprintf_P(PSTR(","));
	uprintf_P(PSTR("\"%s\""), strcpy_P(json_string, name));
	uprintf_P(PSTR(":"));
	uprintf_P(PSTR("\"%d\""), value);
}
//
// add pair with ram float value
void json_pair_nextf(PGM_P name, double value){
	uprintf_P(PSTR(","));
	uprintf_P(PSTR("\"%s\""), strcpy_P(json_string, name));
	uprintf_P(PSTR(":"));
	uprintf_P(PSTR("\"%0.2f\""), value);
}
//
// end the JSON object and add newline terminator
void json_end(){
	uprintf_P(PSTR("}\n"));
}
//
// JSON functions for each JAC element
//
// blank the JAC screen
void appBlank(){
	uprintf_P(PSTR("\n"));
	json_pair_first(strEXE, strBLANK);json_end();
}
//
// Add title or label text
void appAddText(PGM_P text, PGM_P gravity, double weight, PGM_P size){
	json_pair_first(strEXE, strADDTEXT);
	json_pair_nexts(strTEXT, text);
	json_pair_nexts(strGRAVITY, gravity);
	json_pair_nextf(strWEIGHT, weight);
	json_pair_nexts(strSIZE, size);
	json_end();
}
//
// Add vertical space n pixels in height
void appAddVerticalSpace(int pixelHeight){
	json_pair_first(strEXE, strADDSPACE);
	json_pair_nexti(strHEIGHT, pixelHeight);
	json_end();
}
//
// Add a divider line, same as vertical space but colored background
void appAddDividerLine(int pixelHeight){
	json_pair_first(strEXE, strADDLINE);
	json_pair_nexti(strHEIGHT, pixelHeight);
	json_end();
}
//
// Simply move cursor to next line on JAC console
void appAddNewLine(){
	json_pair_first(strEXE, strNEWLINE);
	json_end();
}
//
// Add an ON/OFF switch
void 	appAddSwitch(int id, PGM_P text, PGM_P gravity, double weight, PGM_P size, bool state){
	json_pair_first(strEXE, strADDSWITCH);
	json_pair_nexti(strID, id);
	json_pair_nexts(strTEXT, text);
	json_pair_nexts(strGRAVITY, gravity);
	json_pair_nextf(strWEIGHT, weight);
	json_pair_nexts(strSIZE, size);
	json_pair_nexts(strSTATE, state?strON:strOFF);
	json_end();
}
//
// Add a check box
void 	appAddCheck(int id, PGM_P text, PGM_P gravity, double weight, PGM_P size, bool state){
	json_pair_first(strEXE, strADDCHECK);
	json_pair_nexti(strID, id);
	json_pair_nexts(strTEXT, text);
	json_pair_nexts(strGRAVITY, gravity);
	json_pair_nextf(strWEIGHT, weight);
	json_pair_nexts(strSIZE, size);
	json_pair_nexts(strCHECKED, state?strYES:strNO);
	json_end();
}
//
// Add a single line EditText field
void 	appAddEditText(int id, char* text, PGM_P gravity, double weight,
										PGM_P size, int length, PGM_P textType){
	json_pair_first(strEXE, strADDEDIT);
	json_pair_nexti(strID, id);
	json_pair_nextsc(strTEXT, text);
	json_pair_nexts(strGRAVITY, gravity);
	json_pair_nextf(strWEIGHT, weight);
	json_pair_nexts(strSIZE, size);
	json_pair_nexti(strLENGTH, length);
	json_pair_nexts(strTYPE, textType);
	json_end();
}
//
// retrieve the value of an EditText field
void getEditText(int id){
	json_pair_first(strEXE, strGETEDIT);
	json_pair_nexti(strID, id);
	json_end();
}
//
// set new value into an EditText field
void setEditText(int id, int value){
	json_pair_first(strEXE, strSETEDIT);
	json_pair_nexti(strID, id);
	json_pair_nexti(strTEXT, value);
	json_end();
}
//
// Add a simple button
void 	appAddButton(int id, PGM_P text, double weight, PGM_P size){
	json_pair_first(strEXE, strADDBUTTON);
	json_pair_nexti(strID, id);
	json_pair_nexts(strTEXT, text);
	json_pair_nextf(strWEIGHT, weight);
	json_pair_nexts(strSIZE, size);
	json_end();
}
//
// Add a seek bar
void 	appAddSeekBar(int id, int level, int max, double weight){
	json_pair_first(strEXE, strADDSEEK);
	json_pair_nexti(strID, id);
	json_pair_nexti(strLEVEL, level);
	json_pair_nexti(strMAX, max);
	json_pair_nextf(strWEIGHT, weight);
	json_end();
}
//
// retrieve the current level of a seek bar
void getSeekLevel(int id){
	json_pair_first(strEXE, strGETSEEK);
	json_pair_nexti(strID, id);
	json_end();
}
//
// set a new level for a seek bar
void setSeekLevel(int id, int value){
	json_pair_first(strEXE, strSETSEEK);
	json_pair_nexti(strID, id);
	json_pair_nexti(strLEVEL, value);
	json_end();
}
//
// start a radio button group
void addRadioGroup(PGM_P orientation){
	json_pair_first(strEXE, strRADIOGROUP);
	json_pair_nexts(strORIENTATION, orientation);
	json_end();
}
//
// Add a RadioButton to the current group
void 	appAddRadioButton(int id, PGM_P text, double weight, PGM_P size, bool state){
	json_pair_first(strEXE, strADDRADIOBUTTON);
	json_pair_nexti(strID, id);
	json_pair_nexts(strTEXT, text);
	json_pair_nextf(strWEIGHT, weight);
	json_pair_nexts(strSIZE, size);
	json_pair_nexts(strSELECTED, state?strYES:strNO);
	json_end();
}
//
// Display a pop up message on the screen from flash string
void Toast_P(PGM_P msg){
	json_pair_first(strEXE, strTOAST);
	json_pair_nexts(strTEXT, msg);
	json_end();
}
//
//
//
// End of JSON routines
//-----------------------------------------------------------------------------
//-----------------------------------------------------------------------------
// Setup/display the JAC screen for this application
//
void setupAppScreen(void){
	// start with a clear screen
	appBlank();

	// add app title
	appAddVerticalSpace(10);
	appAddText(PSTR("JAC_test.c"), strCENTER, 1.0, strLARGE);
	appAddDividerLine(5);

	// on-off switch
	#define ID_LED_POWER_SWITCH 1
	appAddText(PSTR("LED Power"), strLEFT, 1.0, strMEDIUM);
	appAddSwitch(ID_LED_POWER_SWITCH, strNULL_TEXT, strRIGHT, 0.0, strLARGE, eeprom_values.powerOn);
	appAddDividerLine(5);

	// blink selection checkBox
	#define ID_BLINK_CHECKBOX 2
	appAddText(PSTR("Blink LED's"), strLEFT, 1.0, strMEDIUM);
	appAddCheck(ID_BLINK_CHECKBOX, strNULL_TEXT, strRIGHT, 0.0, strLARGE, eeprom_values.blinking);

	// only draw the blink options if the blink check box is selected
	if(eeprom_values.blinking){
		appAddNewLine();
		// allow the user to enter a specific value into an EditText field
		appAddText(PSTR("Hertz (1 - 50)"), strLEFT, 1.0, strMEDIUM);
		#define ID_HERTZ_EDITTEXT 3
		char hz[4];
		sprintf_P(hz, PSTR("%d"), 500/eeprom_values.blinkMs);
		appAddEditText(ID_HERTZ_EDITTEXT, hz, strRIGHT, 0.0, strLARGE, 3, strINTEGER);
		// put some space between the text field and the SET button
		appAddText(PSTR("    "), strRIGHT, 0.0, strMEDIUM);
		// the user will click the set button to apply the value in the EditText field
		#define ID_HERTZ_BUTTON 4
		appAddButton(ID_HERTZ_BUTTON, PSTR("SET"), 0.0, strSMALL);
		appAddNewLine();
		// or the user can use the seek bar to change the blink rate
		// the seek bar and edit test field will be sync'd by our code in main
		appAddText(PSTR(" 1"), strLEFT, 0.0, strLARGE);
		#define ID_HERTZ_SEEKBAR 5
		appAddSeekBar(ID_HERTZ_SEEKBAR, 500/eeprom_values.blinkMs-1, 49, 1.0);
		appAddText(PSTR("50 "), strRIGHT, 0.0, strLARGE);
	}
	appAddDividerLine(5);

	// add a radio group and buttons to select LED color or ALL
	appAddText(PSTR("Show LED Color"), strCENTER, 1.0, strMEDIUM);
	appAddNewLine();
	addRadioGroup(strHORIZONTAL);
	#define ID_RADIO_RED 10
	appAddRadioButton(ID_RADIO_RED, PSTR("Red"), 0.25, strMEDIUM, eeprom_values.redOn);
	#define ID_RADIO_GREEN 11
	appAddRadioButton(ID_RADIO_GREEN, PSTR("Green"), 0.25, strMEDIUM, eeprom_values.greenOn);
	#define ID_RADIO_BLUE 12
	appAddRadioButton(ID_RADIO_BLUE, PSTR("Blue"), 0.25, strMEDIUM, eeprom_values.blueOn);
	#define ID_RADIO_ALL 13
	appAddRadioButton(ID_RADIO_ALL, PSTR("All"), 0.25, strMEDIUM, eeprom_values.allOn);
	appAddDividerLine(5);

	// add a couple of buttons to save or load setup data from EEPROM
	appAddVerticalSpace(75);
	appAddText(PSTR("EEPROM Settings"), strCENTER, 1.0, strMEDIUM);
	appAddNewLine();
	#define ID_SAVE_BUTTON 100
	appAddButton(ID_SAVE_BUTTON, PSTR("SAVE"), 0.5, strSMALL);
	#define ID_LOAD_BUTTON 101
	appAddButton(ID_LOAD_BUTTON, PSTR("LOAD"), 0.5, strSMALL);

	// add a centered button to test/reset the error indicator
	#define ID_CLEAR_ERROR_BUTTON 200
	appAddVerticalSpace(75);
	appAddText(PSTR(""), strCENTER, 0.5, strMEDIUM);
	appAddButton(ID_CLEAR_ERROR_BUTTON, PSTR("CLEAR ERROR"), 0.0, strSMALL);
	appAddText(PSTR(""), strCENTER, 0.5, strMEDIUM);
}

//**********************************************************************
//**********************************************************************

int main() {
	// initialize serial IO
	serial_init();

	// retrieve parameters from eeprom
	eeprom_read_block(&eeprom_values,(void*)EEPROM_VALUES_ADDR,sizeof(eeprom_values));

	// initialize parameters if unexpected version
	if(eeprom_values.version != 2){
		eeprom_values.version = 2;
		eeprom_values.powerOn = true;
		eeprom_values.redOn = false;
		eeprom_values.greenOn = false;
		eeprom_values.blueOn = true;
		eeprom_values.allOn = false;
		eeprom_values.blinking = true;
		eeprom_values.blinkMs = 125;
		eeprom_write_block(&eeprom_values,(void*)EEPROM_VALUES_ADDR,sizeof(eeprom_values));
	}

	// Reduce power as much as possible and set sleep mode
	PRR = _BV(PRTWI)			// TWI
			| _BV(PRTIM2)			// Timer2
			| _BV(PRTIM1)			// Timer1
			| _BV(PRTIM0)			// Timer0
			| _BV(PRSPI)			// SPI
			| _BV(PRADC)			// ADC
//			| _BV(PRUSART0)		// USART
			;
	// disable digital inputs
	DIDR0 = _BV(ADC0D)
				| _BV(ADC1D)
				| _BV(ADC2D)
				| _BV(ADC3D)
				| _BV(ADC4D)
				| _BV(ADC5D)
				;
//	DIDR1 = _BV(AIN1D)
//				| _BV(AIN0D)
//				;
	set_sleep_mode(SLEEP_MODE_IDLE);

	// setup LED ports
	OUTPUT(LED_PWR);
	OUTPUT(LED_RED);
	OUTPUT(LED_BLUE);
	OUTPUT(LED_GREEN);
	OUTPUT(JSON_ERROR_GND);
	OUTPUT(JSON_ERROR_LED);

	// enable interrupts
	sei();

	// apply EEPROM settings
	applyPowerSetting();

	// initialize JSMN parser
	#define MAX_JSON_PAIRS 10
	jsmn_parser jp;
	jsmntok_t jt[MAX_JSON_PAIRS<<1];
	jsmnerr_t rc;

	// initialize variables used in main loop
	char jsonBuffer[JSON_OBJECT_BUFFER_LENGTH]; // inbound JSON buffer
	uint8_t jsonIndex = 0;
	int id = 0;	// conversion of id field
	uint16_t iHertz; // conversion of hertz

	// setup the app screen on reboot	and give toast message
	setupAppScreen();
	Toast_P(PSTR("Reset"));

	// process inbound JSON objects
	while(true){
		while(r_out != r_in){													// data in serial buffer?, process all of it
			jsonBuffer[jsonIndex] = r_buff[r_out++];		// get a byte
			r_out &= Q_MASK;														// manage queue, wrap pointer if end
			if(jsonBuffer[jsonIndex] == '\n'){					// have complete JSON object?
				jsonBuffer[jsonIndex]=0x00;								// terminate object string and process
				memset(&jp, 0x00, sizeof(jp));
				memset(jt, 0x00, sizeof(jt));
				jsmn_init(&jp);														// init JSMN for JSON parse
				rc = jsmn_parse(&jp, jsonBuffer, jt, MAX_JSON_PAIRS<<1);
				if(rc == JSMN_SUCCESS){										// good JSON?
					jsMakeStrings(jt, jsonBuffer);					// put field terminators in json string
					if(!duplicates(jt,jsonBuffer)){					// ensure good JSON content
						//
						// setup/display the screen on JAC request
						if(strcmp_P(jsGetValue_P(jsonBuffer, jt, strEXE), strSCREEN)==0){
							setupAppScreen();
						}
					
						// check for EXE : ACTION
						if(strcmp_P(jsGetValue_P(jsonBuffer, jt, strEXE), strACTION)==0){
							// get the ID
							id = atoi(jsGetValue_P(jsonBuffer, jt, strID));
							// and process the JAC action for given ID
							switch(id){
							//
							case ID_LED_POWER_SWITCH:
								// 
								if(strcmp_P(jsGetValue_P(jsonBuffer, jt, strSTATE), strON)==0){
									// STATE == ON
									eeprom_values.powerOn=true;
								} else {
									eeprom_values.powerOn=false;
								}
								applyPowerSetting();
								break;
							//
							case ID_BLINK_CHECKBOX:
								if(strcmp_P(jsGetValue_P(jsonBuffer, jt, strCHECKED), strYES)==0){
									// CHECKED == YES
									eeprom_values.blinking=true;
								} else {
									eeprom_values.blinking=false;
								}
								setupAppScreen();
								break;
							//
							case ID_HERTZ_BUTTON:
								if(strcmp_P(jsGetValue_P(jsonBuffer, jt, strSTATE), strCLICKED)==0){
									// STATE == CLICKED
									getEditText(ID_HERTZ_EDITTEXT);
								}
								break;
							//
							case ID_HERTZ_EDITTEXT:
								iHertz = atoi(jsGetValue_P(jsonBuffer, jt, strTEXT));
								// Get value of hertz from EditText field
								if(iHertz==0){
									iHertz = 1;
									Toast_P(PSTR("Min Hertz is 1"));
									setEditText(ID_HERTZ_EDITTEXT, 1);
								}
								if(iHertz>50){
									iHertz = 50;
									Toast_P(PSTR("Max Hertz is 50"));
									setEditText(ID_HERTZ_EDITTEXT, 50);
								}	
								if(iHertz>0 && iHertz < 51){
									eeprom_values.blinkMs = (int)(500.0/(double)iHertz);
									if(ms_count>=eeprom_values.blinkMs) ms_count = 0;
								}
								// set SeekBar level to match EditText value
								// SeekBar range is zero based
								setSeekLevel(ID_HERTZ_SEEKBAR, iHertz-1);
								break;
							//
							case ID_HERTZ_SEEKBAR:
								iHertz = atoi(jsGetValue_P(jsonBuffer, jt, strLEVEL))+1;
								// Get value of hertz from SeekBar level
								eeprom_values.blinkMs = (int)(500.0/(double)iHertz);
									if(ms_count>=eeprom_values.blinkMs) ms_count = 0;
								// set EditText value to match SeekBar level
								setEditText(ID_HERTZ_EDITTEXT, iHertz);
								break;
							//
							case ID_RADIO_RED:
								if(strcmp_P(jsGetValue_P(jsonBuffer, jt, strSELECTED), strYES)==0){
									// SELECTED == YES
									// set config states accordingly
									eeprom_values.redOn = true;
									eeprom_values.greenOn = false;
									eeprom_values.blueOn = false;
									eeprom_values.allOn = false;
									if(ms_count>=eeprom_values.blinkMs) ms_count = 0;
								}
								break;
							//
							case ID_RADIO_GREEN:
								if(strcmp_P(jsGetValue_P(jsonBuffer, jt, strSELECTED), strYES)==0){
									// SELECTED == YES
									// set config states accordingly
									eeprom_values.redOn = false;
									eeprom_values.greenOn = true;
									eeprom_values.blueOn = false;
									eeprom_values.allOn = false;
									if(ms_count>=eeprom_values.blinkMs) ms_count = 0;
								}
								break;
							//
							case ID_RADIO_BLUE:
								if(strcmp_P(jsGetValue_P(jsonBuffer, jt, strSELECTED), strYES)==0){
									// SELECTED == YES
									// set config states accordingly
									eeprom_values.redOn = false;
									eeprom_values.greenOn = false;
									eeprom_values.blueOn = true;
									eeprom_values.allOn = false;
									if(ms_count>=eeprom_values.blinkMs) ms_count = 0;
								}
								break;
							//
							case ID_RADIO_ALL:
								if(strcmp_P(jsGetValue_P(jsonBuffer, jt, strSELECTED), strYES)==0){
									// SELECTED == YES
									// set config states accordingly
									eeprom_values.redOn = false;
									eeprom_values.greenOn = false;
									eeprom_values.blueOn = false;
									eeprom_values.allOn = true;
									if(ms_count>=eeprom_values.blinkMs) ms_count = 0;
								}
								break;
							//
							case ID_SAVE_BUTTON:
								if(strcmp_P(jsGetValue_P(jsonBuffer, jt, strSTATE), strCLICKED)==0){
									// STATE == CLICKED
									eeprom_write_block(&eeprom_values,(void*)EEPROM_VALUES_ADDR,
																			sizeof(eeprom_values));
									Toast_P(PSTR("Configuration saved to EEPROM"));
								}
								break;
							//
							case ID_LOAD_BUTTON:
								if(strcmp_P(jsGetValue_P(jsonBuffer, jt, strSTATE), strCLICKED)==0){
									// STATE == CLICKED
									eeprom_read_block(&eeprom_values,(void*)EEPROM_VALUES_ADDR,
																			sizeof(eeprom_values));
									ms_count = 0;
									applyPowerSetting();
									Toast_P(PSTR("Configuration loaded from EEPROM"));
									setupAppScreen();
								}
								break;
							//
							case ID_CLEAR_ERROR_BUTTON:
								if(strcmp_P(jsGetValue_P(jsonBuffer, jt, strSTATE), strCLICKED)==0){
									// STATE == CLICKED, 
									SET(JSON_ERROR_LED);
									_delay_ms(100);
									CLEAR(JSON_ERROR_LED);
								}
								break;
							//
							default:
								// unknown error occured
								SET(JSON_ERROR_LED);
								break;
							}
						}
					}else{
						// jsm error occured
						SET(JSON_ERROR_LED);
					}
				} else {
					// duplicate field in JSON error
					SET(JSON_ERROR_LED);
				}
				memset(jsonBuffer, 0x00, jsonIndex);
				jsonIndex = 0;	// processing complete, reset buffer
			} else {
				jsonIndex++;	// continue to accumlate bytes of JSON object
			}
		}
	// save a little power,
	// sleep between received bytes and timer events
	if(r_out == r_in){
		sleep_enable();
		sleep_cpu();
		sleep_disable();
		}
	}
}

