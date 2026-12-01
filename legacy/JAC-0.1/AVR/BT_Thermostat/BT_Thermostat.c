                                                                                                                                                                                                                                                                                                  //
//	BT_Thermostat.c - ATmega328P
//
//	Get relative humidity and temperature from DHTxx sensor
//	and display values on LCD. Also provide bluetooth interface
//	to display values on cell phone.
//
//	Use input capture feature of timer1 to measure pulse width
//	from sensor on one wire signal line.
//
//	Use watchdog to control sample rate.
//
//	Use timer0 for start signal and data transfer delays.
//
//#define USING_DHT11
#define USING_DHT22
//
#include <avr/io.h> 
#include <avr/interrupt.h>
#include <avr/sleep.h>
#include <stdlib.h>
#include <stdbool.h>
#include <avr/pgmspace.h>
#include <avr/eeprom.h>
#include <stdio.h>
#include <string.h>
#include <ctype.h>

#include <libNoter/jsmn.h>
#include <libNoter/pin_io_macros.h>
#define __ALT1_PINS
#include <libNoter/lcd_Noter_4_bit.h>
#include <libNoter/JSON_utility.h>
#include <libNoter//TWI.h>

// settings for I2C
#define SRAM_SIZE 256
uint8_t I2C_buffer[SRAM_SIZE]; // room to read all SRAM from DS3232
#define RTC_SLAVE_ADDRESS 0b1101000 // DS3232 RTC
void handle_I2C_error(volatile uint8_t TWI_match_addr, uint8_t status);

// local functions
void showbits(void);
void get_DS3232_datetime(void);
void set_time(uint8_t hours, uint8_t minutes, uint8_t seconds, bool am, bool fmt_12);
void get_DS3232_temperature(void);
void get_reg(uint8_t addr, int size);
void put_reg(uint8_t addr, int size);
void showConnected(void);
void clearConnected(void);

// define ports, pins
// one wire interface to DHTxx, DS3232 clock interrupt, bluetooth module status
#define DHTxx							B,0		// ICP1
#define RTC_INTERRUPT			D,2		// INT0
#define BLUETOOTH_STATUS	B,2		// PCINT2
#define SPI_SS							B,2		// SPI Slave select
#define ERROR_INDICATOR	C,0		// diskio, rtc, sensor, bluetooth - any error

// save capture pulse width in timer ticks and convert to 0's and 1's
volatile uint16_t pulse_width[50];
volatile uint8_t pulse_count = 0;
volatile uint8_t istart;
volatile uint16_t threshold;
// final values for display or other control
volatile double DHTxx_d_humidity=0;
volatile double DHTxx_d_temperature=0;
volatile bool bluetooth_connected=false;
bool bluetooth_msg_visible=false;
volatile uint16_t connect_count=0;
// state table for delay timer
#define STATE_NONE				0
#define STATE_START				1
#define STATE_TRANSFER		2	
volatile uint8_t state = STATE_NONE;
// startup delays
#if defined(USING_DHT11)
	#define START_MS 20
#elif defined(USING_DHT22)
	#define START_MS 2
#endif
// DHTxx transfer time allowed
#define TRANSFER_MS 10
// Misc counters, flags, etc.
volatile uint8_t ms_count=0;
volatile uint8_t TCCR0B_prescaler=0;
volatile bool results_ready=false;

// eeprom configuration data is loaded at startup
typedef struct {
	uint8_t						version;				// version/format of CONFIG_VALUES
	uint8_t						rate_selection;	// index of selected item in spinner array
	char							timezone[50];		// timezone to use
} CONFIG_VALUES;
#define CONFIG_ADDR 0
CONFIG_VALUES		config_values;

/*
typedef struct {
	uint8_t							type;
		#define		UNUSED						0xFF
		#define		HEAT_ON						1
		#define		HEAT_OFF					2
		#define		COOL_ON						3
		#define		COOL_OFF					4
		#define		MONITOR						5
		#define		NEW_HEAT_OFF			6
		#define		NEW_HEAT_ON			7
		#define		NEW_COOL_OFF			8
		#define		NEW_COOL_ON			9
	int16_t							temperature;	// +- temperature * 10 in farenheight
	uint8_t							humidity; 		// 1 - 100
	TIME_STAMP					when;
} LOG_ENTRY;
*/

//
typedef struct {
	uint8_t							version; 
	double							heat_off_tempString;
	double							heat_on_tempString;
	double							cool_off_tempString;
	double							cool_on_tempString;
	double							d_reserved_1;
	double							d_reserved_2;
	bool								heat_enable;
	bool								cool_enable;
	bool								b_reserved_1;
} EEPROM_VALUES;
EEPROM_VALUES					eeprom_values;
#define EEPROM_VALUES_ADDR 0

// format of system date/time recieved from JAC
typedef struct {
	char								year[4];
	char								eos1;
	char								month[2];
	char								eos2;
	char								date[2];
	char								eos3;
	char								day[1];
	char								eos4;
	char								hour[2];
	char								eos5;
	char								minute[2];
	char								eos6;
	char								second[2];
	char								eos7;
} JAC_DATE_TIME;
JAC_DATE_TIME*				pJacDateTime;
	
// LCD stream file - enable printf in functions outside of main()
FILE lcd_stream;

// capture pulse width
ISR(TIMER1_CAPT_vect, ISR_BLOCK) {
	TCNT1 = 0;														// reset tick counter
	TCCR1B ^= _BV(ICES1);									// capture next edge
	TIFR1 |= _BV(ICF1);										// set capture flag after edge change
	if(READ(DHTxx)==0) 										// at end of +VCC pulse?
		pulse_width[pulse_count++] = ICR1; 	// save width in timer ticks
}

// watchdog start DHTxx sample
ISR(WDT_vect, ISR_NOBLOCK){
	TCCR0B = 0; 								// turn off timer
	TCNT0 = 0;									// reset timer count
	ms_count = 0;								// reset ms count
	state = STATE_START;				// set next state
	pulse_count = 0;						// reset pulse count
	CLEAR(DHTxx);								// begin start signal
	TCCR0B = TCCR0B_prescaler;	// restart timer
}

ISR(TIMER2_COMPA_vect, ISR_NOBLOCK){
	connect_count++;
	if(connect_count > 150){
		connect_count = 150;
		bluetooth_connected = true;
	}
}

ISR(PCINT0_vect, ISR_NOBLOCK){
	connect_count = 0;
	if(READ(BLUETOOTH_STATUS)!=1){
		bluetooth_connected = false;
	}
}

// ms timer for DHTxx startup and transfer delays
ISR(TIMER0_COMPA_vect, ISR_NOBLOCK){
	ms_count++;
	if(state == STATE_START){
		if(ms_count >= START_MS)
			TCCR0B = 0; 								// turn off timer
			ms_count = 0;								// reset ms count
			TCNT0 = 0;									// reset timer count
			state = STATE_TRANSFER;			// set next state
			PULLUP_ON(DHTxx);						// prepare to read
			TCCR0B = TCCR0B_prescaler;	// restart timer
	}
	if(state == STATE_TRANSFER){
		if(ms_count >= TRANSFER_MS){
			TCCR0B = 0; 								// turn off timer
			ms_count = 0;								// reset ms count
			TCNT0 = 0;									// reset timer count
			state = STATE_NONE;					// reset state
			OUTPUT(DHTxx);							// set DHTxx line idle
			if(pulse_count>=40){				// convert pulses to bits and calc results
				// convert only last 40 bits receivedrate_selection
				istart = pulse_count-40;
				// convert pulses to bits and show RH (relative humidity), TF (temperature in farenheit)
				uint16_t humidity=0;
				uint16_t temperature=0;
				uint8_t checksum=0;
				uint8_t test;
				int i;
				// if the pulse width is > threshold ticks, it's a 1
				for(i=istart;i<istart+16;i++){
					humidity = (humidity<<1)|(pulse_width[i]>threshold?1:0); 
				}
				for(i=istart+16;i<istart+32;i++){
					temperature = (temperature<<1)|(pulse_width[i]>threshold?1:0); 
				}
				for(i=istart+32;i<istart+40;i++){
					checksum = (checksum<<1)|(pulse_width[i]>threshold?1:0); 
				}
				test = (humidity>>8) + (humidity&0xFF) + (temperature>>8) + (temperature&0xFF);
				if(checksum != test){
					showbits();
					lcd_goto_position(1,12);
					fprintf_P(&lcd_stream, PSTR("cs error")); // checksum error
					lcd_goto_position(2,12);
					fprintf_P(&lcd_stream, PSTR("%X"), checksum); 
					lcd_goto_position(3,12);
					fprintf_P(&lcd_stream, PSTR("%X"), test); 
				} else {
					#if defined(USING_DHT11)
						DHTxx_d_humidity = (double)((humidity&0x7FFF)>>8)+((double)((humidity&0x7F)/10);
						DHTxx_d_temperature = (double)((temperature&0x7FFF)>>8)+((double)((temperature&0x7F)/10);

					#elif defined(USING_DHT22)
						DHTxx_d_humidity = (double)(humidity&0x7FFF)/10.0;
						DHTxx_d_temperature = (double)(temperature&0x7FFF)/10.0;
					#endif
					if(temperature & 0x8000) DHTxx_d_temperature *= -1;
					DHTxx_d_temperature = (9.0/5.0*DHTxx_d_temperature)+32.0;
					results_ready = true;
				}
			} else {
				// didn't get at least 40 pulses
				lcd_clear_and_home();
				lcd_goto_position(2,0);
				fprintf_P(&lcd_stream, PSTR("comm error:")); 
				lcd_goto_position(3,0);
				fprintf_P(&lcd_stream, PSTR("pulse count %d"), pulse_count); 
			}
		}
	}
}
// DS3232 Real Time Clock formats and static data
//
// within a structure typedef:
// 	bit field order is reversed within a byte,
// 	do not span bytes with bit fields.
// using avr-gcc version 4.5.3
//
#define SECONDS_ADDR				0x00
typedef struct{
	uint8_t		ones:						4;
	uint8_t		tens:						3;
} SECONDS;

#define MINUTES_ADDR				0x01
typedef struct{
	uint8_t		ones:						4;
	uint8_t		tens:						3;
} MINUTES;

#define HOURS_ADDR					0x02
typedef struct{
	uint8_t		ones:						4;
	uint8_t		ten:						1;
	uint8_t		am_pm_twenty:		1;
	bool			_12_24:					1;	
} HOURS;

#define DAY_ADDR						0x03
typedef struct{
	uint8_t		day:						3;
} DAY;
DAY *pDay = (DAY *)I2C_buffer;

#define DATE_ADDR						0x04
typedef struct{
	uint8_t		ones:						4;
	uint8_t		tens:						2;
} DATE;

#define MONTH_ADDR					0x05
typedef struct{
	uint8_t		ones:						4;
	uint8_t		tens:						1;
	char			unused:					2;
	uint8_t		century:				1;
} MONTH;

#define YEAR_ADDR						0x06
typedef struct{
	uint8_t		ones:						4;
	uint8_t		tens:						4;
} YEAR;

#define A1_SECONDS_ADDR			0x07
typedef struct{
	uint8_t		ones:						4;
	uint8_t		tens:						3;
	bool 			A1M1:						1;
} A1_SECONDS;

#define A1_MINUTES_ADDR			0x08
typedef struct{
	uint8_t		ones:						4;
	uint8_t		tens:						3;
	bool 			A1M2:						1;
} A1_MINUTES;

#define A1_HOURS_ADDR				0x09
typedef struct{
	uint8_t		ones:						4;
	uint8_t		ten:						1;
	uint8_t		am_pm_twenty:		1;
	bool			_12_24:					1;
	bool 			A1M3:						1;
} A1_HOURS;

#define A1_DATE_ADDR				0x0A
typedef struct{
	uint8_t		ones:						4;
	uint8_t		tens:						2;
	bool			dy_dt:					1;
	bool			A1M4:						1;
} A1_DATE;

#define A2_MINUTES_ADDR			0x0B
typedef struct{
	uint8_t		ones:						4;
	uint8_t		tens:						3;
	bool 			A2M2:						1;
} A2_MINUTES;

#define A2_HOURS_ADDR				0x0C
typedef struct{
	uint8_t		ones:						4;
	uint8_t		ten:						1;
	uint8_t		am_pm_twenty:		1;
	bool			_12_24:					1;
	bool 			A2M3:						1;
} A2_HOURS;

#define A2_DATE_ADDR				0x0D
typedef struct{
	uint8_t		ones:						4;
	uint8_t		tens:						2;
	bool			dy_dt:					1;
	bool			A2M4:						1;
} A2_DATE;

#define CONTROL_ADDR				0x0E
typedef struct{
	bool			A1IE:						1;
	bool			A2IE:						1;
	bool			INTCN:					1;
	uint8_t		RS:							2;
	bool			CONV:						1;
	bool			BBSQW:					1;
	bool			EOSC:						1;
} CONTROL;
CONTROL *pControl = (CONTROL *)I2C_buffer;

#define CONTROL_STATUS_ADDR	0x0F
typedef struct{
	bool			A1F:						1;
	bool			A2F:						1;
	bool			BSY:						1;
	bool			EN32kHz:				1;
	uint8_t		CRATE:					2;
	bool			BB32kHz:				1;
	bool			OSF:						1;
} CONTROL_STATUS;
CONTROL_STATUS *pControlStatus = (CONTROL_STATUS *)I2C_buffer;

#define AGING_OFFSET_ADDR	 	0x10
typedef struct{
	int8_t		value;
} AGING_OFFSET;

#define TEMPERATURE_ADDR		0x11
typedef struct{
	int8_t		celsius;
	char			unused:					6;
	uint8_t		fraction:				2;
} TEMPERATURE;
TEMPERATURE *pTemperature = (TEMPERATURE *)I2C_buffer;

#define USER_SRAM_ADDR	 		0x14
typedef struct{
	char			data[236];
} USER_SRAM;

#define SRAM_ADDR 					0x00
typedef struct{
	SECONDS					seconds;
	MINUTES					minutes;
	HOURS						hours;
	DAY							day;
	DATE						date;
	MONTH						month;
	YEAR						year;
	A1_SECONDS			a1_seconds;
	A1_MINUTES			a1_minutes;
	A1_HOURS				a1_hours;
	A1_DATE					a1_date;
	A2_MINUTES			a2_minutes;
	A2_HOURS				a2_hours;
	A2_DATE					a2_date;
	CONTROL					control;
	CONTROL_STATUS	control_status;
	AGING_OFFSET		aging_offset;
	TEMPERATURE			temperature;
	uint8_t					unused;
	USER_SRAM				user_sram;
} SRAM;

SRAM *pSram = (SRAM *)I2C_buffer;

// useful DS3232 register subsets
#define TIME_ADDR 0x00
typedef struct{
	SECONDS					seconds;
	MINUTES					minutes;
	HOURS						hours;
	DAY							day;
	DATE						date;
	MONTH						month;
	YEAR						year;
} TIME;
TIME *pTime = (TIME *)I2C_buffer;

#define ALARM1_ADDR 0x07
typedef struct{
	A1_SECONDS			a1_seconds;
	A1_MINUTES			a1_minutes;
	A1_HOURS				a1_hours;
	A1_DATE					a1_date;
} ALARM1;
ALARM1 *pAlarm1 = (ALARM1 *)I2C_buffer;

uint8_t 					*pAddr = I2C_buffer;		// static address pointer for DS3232 SRAM & eeprom

double 				celsius;
double 				DS3232_fahrenheit;
void get_DS3232_temperature(void){
	get_reg(TEMPERATURE_ADDR, sizeof(TEMPERATURE));
	celsius = (double)pTemperature->celsius + (double)pTemperature->fraction/4.0;
	DS3232_fahrenheit = celsius*9/5+32;
}

// current date fields
uint8_t DS3232_hours;
uint8_t DS3232_minutes;
uint8_t DS3232_seconds;
uint8_t DS3232_year;
uint8_t DS3232_month;
uint8_t DS3232_date;
char DS3232_day[4];
void get_DS3232_datetime(void){
	get_reg(TIME_ADDR, sizeof(TIME)); // get current time fields
	DS3232_hours = (pTime->hours.am_pm_twenty*20)+(pTime->hours.ten*10) + pTime->hours.ones;
	DS3232_minutes = (pTime->minutes.tens*10) + pTime->minutes.ones;
	DS3232_seconds = (pTime->seconds.tens*10) + pTime->seconds.ones;
	DS3232_date = (pTime->date.tens*10) + pTime->date.ones;
	DS3232_month = (pTime->month.tens*10) + pTime->month.ones;
	DS3232_year = (pTime->year.tens*10) + pTime->year.ones;
	switch(pTime->day.day) {
		case 1:
			strcpy_P(DS3232_day, PSTR("Sun"));
			break;
		case 2:
			strcpy_P(DS3232_day, PSTR("Mon"));
			break;
		case 3:
			strcpy_P(DS3232_day, PSTR("Tue"));
			break;
		case 4:
			strcpy_P(DS3232_day, PSTR("Wed"));
			break;
		case 5:
			strcpy_P(DS3232_day, PSTR("Thu"));
			break;
		case 6:
			strcpy_P(DS3232_day, PSTR("Fri"));
			break;
		case 7:
			strcpy_P(DS3232_day, PSTR("Sat"));
			break;
	}
}

void setup_alarm_1second_int(void){
	get_reg(A1_SECONDS_ADDR, sizeof(ALARM1));
	pAlarm1->a1_seconds.A1M1 = 1;
	pAlarm1->a1_minutes.A1M2 = 1;
	pAlarm1->a1_hours.A1M3 = 1;
	pAlarm1->a1_date.A1M4 = 1;
	put_reg(A1_SECONDS_ADDR, sizeof(ALARM1));
	get_reg(CONTROL_ADDR, sizeof(CONTROL));
	pControl->A1IE = 1;
	pControl->INTCN = 1;
	put_reg(CONTROL_ADDR, sizeof(CONTROL));
	
	get_reg(CONTROL_STATUS_ADDR, sizeof(CONTROL_STATUS));
	pControlStatus->A1F=0;
	pControlStatus->OSF=0;
	put_reg(CONTROL_STATUS_ADDR, sizeof(CONTROL_STATUS));
}

uint8_t get_day_of_week(void){
	get_reg(DAY_ADDR, sizeof(DAY));
	return(pDay->day);
}

void set_day_of_week(uint8_t day){
	get_day_of_week();
	pDay->day = day;
	put_reg(DAY_ADDR, sizeof(DAY));
}

// --------------------------------------------------------------------------------------------------------
//
void get_reg(uint8_t addr, int size){
	*pAddr = addr;
	TWI_master_start_write_then_read(	RTC_SLAVE_ADDRESS,	// slave device address
										1,																	// number of bytes to write, address only
										size																// number of bytes to read
										);
	while(TWI_busy);
	if(TWI_error) lprintf_P(PSTR("\r\nTWI error %d\r\n\r\n"), TWI_error); 
}

void put_reg(uint8_t addr, int size){
	uint8_t i;
	for(i=size;i>0;i--) I2C_buffer[i] = I2C_buffer[i-1]; // bump buffer to make room for the write address
	*pAddr = addr;
	TWI_master_start_write(RTC_SLAVE_ADDRESS,	// slave device address
												size + 1						// number of bytes to write
												);
	while(TWI_busy);
	if(TWI_error) lprintf_P(PSTR("\r\nTWI error %d\r\n\r\n"), TWI_error); 
}

//
// Setup/display the JAC screen for this jaclication
char tempString[10];

#define RATE_COUNT 7
const char rate1min[] PROGMEM = "1 Min"; 
const char rate5min[] PROGMEM = "5 Min"; 
const char rate10min[] PROGMEM = "10 Min"; 
const char rate15min[] PROGMEM = "15 Min"; 
const char rate20min[] PROGMEM = "20 Min"; 
const char rate30min[] PROGMEM = "30 Min"; 
const char rate1hour[] PROGMEM = "1 Hour"; 
// cast uint16_t and bypass compiler PROGMEM pointer array declaration bug
const uint16_t rates[RATE_COUNT] PROGMEM = 	{	(uint16_t)rate1min,
																							(uint16_t)rate5min,
																							(uint16_t)rate10min,
																							(uint16_t)rate15min,
																							(uint16_t)rate20min,
																							(uint16_t)rate30min,
																							(uint16_t)rate1hour
																						};
const uint8_t rate_minutes[RATE_COUNT] PROGMEM = {1, 5, 10, 15, 20, 30, 60};								
									
void setupAppScreen(void){
	// start with a clear screen
	jacBlank();

	// add jac title
	jacAddVerticalSpace(10);
	jacAddText(PSTR("Bluetooth Thermostat"), strCENTER, 1, strLARGE);

	jacAddDividerLine(5);
	jacAddVerticalSpace(10);

	jacAddText(PSTR("Current:"), strLEFT, 1, strSMALL);
	jacAddNewLine();
	jacAddText(PSTR("Temperature"), strLEFT, 1, strLARGE);
	sprintf_P(tempString, PSTR("%3.1f"), DHTxx_d_temperature);
	#define TEMPERATURE_ID 20
	jacAddCharStringId(tempString, strRIGHT, 1, strLARGE, TEMPERATURE_ID);
	
	jacAddNewLine();
	jacAddText(PSTR("Humidity"), strLEFT, 1, strLARGE);
	sprintf_P(tempString, PSTR("%3.1f"), DHTxx_d_humidity);
	#define HUMIDITY_ID 30
	jacAddCharStringId(tempString, strRIGHT, 1, strLARGE, HUMIDITY_ID);

	jacAddDividerLine(5);
	jacAddVerticalSpace(10);

	jacAddText(PSTR("Logger:"), strLEFT, 1, strSMALL);
	jacAddNewLine();
	#define SAMPLING_RATE_ID 110
	jacAddText(PSTR("Sample Period "), strLEFT, 1, strLARGE);
	jacAddSpinner(SAMPLING_RATE_ID, strRIGHT, 1, strLARGE);
	for(int i=0;i<RATE_COUNT;i++){
		jacAddSpinnerText(SAMPLING_RATE_ID, (PGM_P)pgm_read_word(&rates[i]));
	}
	jacSelectSpinnerIndex(SAMPLING_RATE_ID, config_values.rate_selection);
	
	jacAddNewLine();
	#define TIMEZONE_ID 111
	jacAddText(PSTR("Timezone "), strLEFT, 1, strLARGE);
	jacAddSpinner(TIMEZONE_ID, strRIGHT, 1, strLARGE);
	jacSpinnerAddTimezonesText(TIMEZONE_ID);
	jacSelectSpinnerText(TIMEZONE_ID, config_values.timezone);

	jacAddNewLine();
	#define DAY_ID 1
	sprintf_P(tempString, PSTR("%s"), DS3232_day);
	jacAddCharStringId(tempString, strLEFT, 2.5, strLARGE, DAY_ID);
	#define DATE_ID 2
	sprintf_P(tempString, PSTR("%d/%02d/%02d"), DS3232_month, DS3232_date, DS3232_year);
	jacAddCharStringId(tempString, strCENTER, 1, strLARGE, DATE_ID);
	#define TIME_ID 10
	sprintf_P(tempString, PSTR("%2d:%02d:%02d"), DS3232_hours, DS3232_minutes, DS3232_seconds);
	jacAddCharStringId(tempString, strRIGHT, 1, strLARGE, TIME_ID);
	#define SET_TIME_ID 100
	jacAddText(PSTR(" "), strLEFT, 0, strLARGE);
	jacAddButton(SET_TIME_ID, PSTR("Set"), 0, strSMALL);

}
/*
	// on-off switch
	#define ID_LED_POWER_SWITCH 1
	jacAddText(PSTR("LED Power"), strLEFT, 1.0, strMEDIUM);
	jacAddSwitch(ID_LED_POWER_SWITCH, strNULL_TEXT, strRIGHT, 0.0, strLARGE, eeprom_values.powerOn);
	jacAddDividerLine(5);

	// blink selection checkBox
	#define ID_BLINK_CHECKBOX 2
	jacAddText(PSTR("Blink LED's"), strLEFT, 1.0, strMEDIUM);
	jacAddCheck(ID_BLINK_CHECKBOX, strNULL_TEXT, strRIGHT, 0.0, strLARGE, eeprom_values.blinking);

	// only draw the blink options if the blink check box is selected
	if(eeprom_values.blinking){
		jacAddNewLine();
		// allow the user to enter a specific value into an EditText field
		jacAddText(PSTR("Hertz (1 - 128)"), strLEFT, 1.0, strMEDIUM);
		#define ID_HERTZ_EDITTEXT 3
		char hz[4];
		sprintf_P(hz, PSTR("%d"), 500/eeprom_values.blinkMs);
		jacAddEditText(ID_HERTZ_EDITTEXT, hz, strRIGHT, 0.0, strLARGE, 3, strINTEGER);
		// put some space between the text field and the SET button
		jacAddText(PSTR("    "), strRIGHT, 0.0, strMEDIUM);
		// the user will click the set button to jacly the value in the EditText field
		#define ID_HERTZ_BUTTON 4
		jacAddButton(ID_HERTZ_BUTTON, PSTR("SET"), 0.0, strSMALL);
		jacAddNewLine();
		// or the user can use the seek bar to change the blink rate
		// the seek bar and edit test field will be sync'd by our code in main
		jacAddText(PSTR(" 1"), strLEFT, 0.0, strLARGE);
		#define ID_HERTZ_SEEKBAR 5
		jacAddSeekBar(ID_HERTZ_SEEKBAR, 500/eeprom_values.blinkMs-1, 49, 1.0);
		jacAddText(PSTR("50 "), strRIGHT, 0.0, strLARGE);
	}
	jacAddDividerLine(5);

	// add a radio group and buttons to select LED color or ALL
	jacAddText(PSTR("Show LED Color"), strCENTER, 1.0, strMEDIUM);
	jacAddNewLine();
	addRadioGroup(strHORIZONTAL);
	#define ID_RADIO_RED 10
	jacAddRadioButton(ID_RADIO_RED, PSTR("Red"), 0.25, strMEDIUM, eeprom_values.redOn);
	#define ID_RADIO_GREEN 11
	jacAddRadioButton(ID_RADIO_GREEN, PSTR("Green"), 0.25, strMEDIUM, eeprom_values.greenOn);
	#define ID_RADIO_BLUE 12
	jacAddRadioButton(ID_RADIO_BLUE, PSTR("Blue"), 0.25, strMEDIUM, eeprom_values.blueOn);
	#define ID_RADIO_ALL 13
	jacAddRadioButton(ID_RADIO_ALL, PSTR("All"), 0.25, strMEDIUM, eeprom_values.allOn);
	jacAddDividerLine(5);

	// add a couple of buttons to save or load setup data from EEPROM
	jacAddText(PSTR("EEPROM Settings"), strCENTER, 1.0, strMEDIUM);
	jacAddNewLine();
	#define ID_SAVE_BUTTON 100
	jacAddButton(ID_SAVE_BUTTON, PSTR("SAVE"), 0.5, strSMALL);
	#define ID_LOAD_BUTTON 101
	jacAddButton(ID_LOAD_BUTTON, PSTR("LOAD"), 0.5, strSMALL);
}
*/
void showConnected(void){
	if(LCD_Enabled){
		lcd_goto_position(3,0);
		lprintf_P(PSTR("*"));
	}
}

void clearConnected(void){
	if(LCD_Enabled){
		lcd_goto_position(3,0);
		lprintf_P(PSTR(" "));
	}
}

// external interrupt from RTC every second
volatile bool INT0_flag = false;
ISR(INT0_vect, ISR_BLOCK){
	INT0_flag = true;
}

typedef void (*CALL_VECTOR)();
CALL_VECTOR wdt_Interrupt =  (void *)(WDT_vect_num << 1);
CALL_VECTOR int0_Interrupt =  (void *)(INT0_vect_num << 1);

// initialize JSMN parser
jsmn_parser jp;
#define JSMN_TOKENS 10
jsmntok_t jt[JSMN_TOKENS];
jsmnerr_t rc;

// initialize variables used in main loop
char jsonBuffer[JSON_OBJECT_BUFFER_LENGTH]; // inbound JSON buffer
uint8_t jsonIndex = 0;
int id = 0;	// conversion of id field

// --------------------------------------------------------------------------------------------------------
int main() {
	// check for LCD attached
	INPUT(LCD_CHECK);
	if(READ(LCD_CHECK)==0){
		LCD_Enabled=false;
	} else {
		// Start up the LCD //
		lcd_init(4, 20);
//		lcd_cursor_blink(true);
		fdev_setup_stream(&lcd_stream, lcd_putchar, 0, _FDEV_SETUP_WRITE); 
		lcd_clear_and_home();
		LCD_Enabled = true;
		lprintf_P(PSTR("Bluetooth Thermostat"));
	}

	// retrieve config from eeprom
	eeprom_read_block(&config_values,(void*)CONFIG_ADDR,sizeof(config_values));
	// initialize if necessary
	if(config_values.version != 3){
		config_values.version = 3;
		config_values.rate_selection = 0;
		strcpy_P(config_values.timezone, PSTR("US/Central"));
		eeprom_write_block(&config_values,(void*)CONFIG_ADDR,sizeof(config_values));
	}

	// Specify startup parameters for the TWI/I2C driver
	TWI_init(	F_CPU, 						// clock frequency
				100000L,							// desired TWI/IC2 bitrate
				I2C_buffer, 					// pointer to comm buffer
				sizeof(I2C_buffer), 	// size of comm buffer
				0											// optional pointer to callback function
				);

	// initialize serial IO for JSON comm
	serial_init();

	// set pulse width for one wire interface
	// if the pulse width is > 50 us, it's a 1
	threshold = 0.00005*F_CPU;	// ticks in 50 us with 1/1 prescaler

	// set one wire interface idle
	SET(DHTxx);
	OUTPUT(DHTxx);

	// setup pin for RTC interrupt every second
	PULLUP_ON(RTC_INTERRUPT); 				// external INT0
	EICRA = _BV(ISC01);								// interrupt on falling edge
	EIMSK = _BV(INT0);								// enable INT0 interrupts
	
	// startup timer for one wire input capture
	TIMSK1 = _BV(ICIE1);
	TCCR1B = _BV(ICES1); // fire on faling edge of pulse
	TCCR1B |= _BV(CS10); // 1/1 prescaler
	
	// set up 1ms timer for start signal and DHTxx transfer
	TIMSK0 = _BV(OCIE0A);						// output compare match A
	TCCR0A = _BV(WGM01);						// CTC mode
	TCCR0B_prescaler = _BV(CS02);		// save prescaler 256 for dynamic start
	OCR0A = 0.001*(F_CPU/256);			// set compare value for 1ms

	// Startup watchdog to control sampling rate
	WDTCSR = _BV(WDCE) | _BV(WDE);														// change enable
	#if defined(USING_DHT11)
		WDTCSR = _BV(WDIE) | _BV(WDP1) | _BV(WDP2);							// 1 sec timeout
	#elif defined(USING_DHT22)
		WDTCSR = _BV(WDIE) | _BV(WDP0) | _BV(WDP1) | _BV(WDP2);	// 2 sec timeout
	#endif

	// Startup 1ms general purpose timer
	TIMSK2 = _BV(OCIE2A);						// output compare match A
	TCCR2A = _BV(WGM21);						// CTC mode
	OCR2A = 0.001*(F_CPU/256);			// set compare value for 1ms
	TCCR2B = _BV(CS21)|_BV(CS22);		// prescaler 256
	

	// setup PCINT2 to monitor Bluetooth connection status
	PULLUP_OFF(BLUETOOTH_STATUS);
	PCICR = _BV(PCIE0);
	PCMSK0 = _BV(PCINT2);

	// enable interrupts
	sei();
	
	// set clock alarm for 1 second interrupt
	setup_alarm_1second_int();

	// initial measurement values via immediate interrupt vector
	wdt_Interrupt();
	int0_Interrupt();

	// setup the jac screen on reboot	and give toast message
	setupAppScreen();
	Toast_P(PSTR("Reset"));

	while(true){
		if(r_out != r_in){														// data in serial buffer?, process all of it
			jsonBuffer[jsonIndex] = r_buff[r_out++];		// get a byte
			r_out &= Q_MASK;														// manage queue, wrap pointer if end
			if(jsonBuffer[jsonIndex] == '\n'){					// have complete JSON object?
				jsonBuffer[jsonIndex]=0x00;								// terminate object string and process
				jsonIndex = 0;														// reset buffer pointer
				jsmn_init(&jp);														// use JSMN
				jsmn_token_init(jt, JSMN_TOKENS);					// use JSMN
				rc = jsmn_parse(&jp, jsonBuffer, jt, 10);	// for JSON parse
				if(rc == JSMN_SUCCESS){										// good JSON?
					jsMakeStrings(jt, jsonBuffer);					// put terminators at token ends
					// setup/display the screen on JAC request
					if(strcmp_P(jsGetValue_P(jsonBuffer, jt, strEXE), strSCREEN)==0){
						setupAppScreen();
						showConnected();
					}
					// current date/time from JAC, update ds3232
					if(strcmp_P(jsGetValue_P(jsonBuffer, jt, strEXE), strDATETIME)==0){
						// get the json datetime field and insert string terminators between sub fields
						pJacDateTime = (JAC_DATE_TIME*)jsGetValue_P(jsonBuffer, jt, strDATETIME);
						pJacDateTime->eos1 = 0x00;
						pJacDateTime->eos2 = 0x00;
						pJacDateTime->eos3 = 0x00;
						pJacDateTime->eos4 = 0x00;
						pJacDateTime->eos5 = 0x00;
						pJacDateTime->eos6 = 0x00;
						pJacDateTime->eos7 = 0x00;
						// get current datetime registers from DS3232
						get_reg(TIME_ADDR, sizeof(TIME));
						// setup datetime registers for ds3232 from json datetime
						pTime->seconds.ones = atoi(pJacDateTime->second)%10;
						pTime->seconds.tens = atoi(pJacDateTime->second)/10;
						pTime->minutes.ones = atoi(pJacDateTime->minute)%10;
						pTime->minutes.tens = atoi(pJacDateTime->minute)/10;
						pTime->hours.ones = atoi(pJacDateTime->hour)%10;
						pTime->hours._12_24 = 0;
						if(atoi(pJacDateTime->hour)>9 && atoi(pJacDateTime->hour)<20){
							pTime->hours.ten = 1;
							pTime->hours.am_pm_twenty = 0;
						}
						if(atoi(pJacDateTime->hour)>19){
							pTime->hours.ten = 0;
							pTime->hours.am_pm_twenty = 1;
						} 
						pTime->day.day = atoi(pJacDateTime->day);
						pTime->date.ones = atoi(pJacDateTime->date)%10;
						pTime->date.tens = atoi(pJacDateTime->date)/10;
						pTime->month.ones = atoi(pJacDateTime->month)%10;
						pTime->month.tens = atoi(pJacDateTime->month)/10;
						pTime->year.ones = (atoi(pJacDateTime->year)-2000)%10;
						pTime->year.tens = (atoi(pJacDateTime->year)-2000)/10;
						// write new datetime registers back to ds3232
						put_reg(TIME_ADDR, sizeof(TIME)); // set current time fields
						Toast_P(PSTR("Device date/time has been set"));
					}

					// check for EXE : SPINNERGETTEXT
					if(strcmp_P(jsGetValue_P(jsonBuffer, jt, strEXE), strSPINNERGETTEXT)==0){
						switch(id){
							//
							case TIMEZONE_ID:
								if(strcmp(config_values.timezone, jsGetValue_P(jsonBuffer, jt, strTEXT)) != 0){
									strcpy(config_values.timezone, jsGetValue_P(jsonBuffer, jt, strTEXT));
									eeprom_write_block(&config_values,(void*)CONFIG_ADDR,sizeof(config_values));
								}
								break;
						}
					}					
					
					// check for EXE : ACTION
					if(strcmp_P(jsGetValue_P(jsonBuffer, jt, strEXE), strACTION)==0){
						// get the ID
						id = atoi(jsGetValue_P(jsonBuffer, jt, strID));
						// and process action for given ID
						switch(id){
							//
							case SET_TIME_ID:
								// set time button pressed, request host date/time.
								jacGetDateTime();
								break;
							case SAMPLING_RATE_ID:
								// sampling rate selected, store in config
								if(config_values.rate_selection != atoi(jsGetValue_P(jsonBuffer, jt, strINDEX))){
									config_values.rate_selection = atoi(jsGetValue_P(jsonBuffer, jt, strINDEX));
									eeprom_write_block(&config_values,(void*)CONFIG_ADDR,sizeof(config_values));
								}
								break;
							case TIMEZONE_ID:
							  jacSpinnerGetText(id);
								break;
						}
					}
				}
			} else {
				jsonIndex++;
			}
		}
		if(results_ready){ // DHTxx sample rate
			results_ready = false;
			// show results on LCD
			if(LCD_Enabled){
				lcd_goto_position(2,0);
				lprintf_P(PSTR("R %0.1f "), DHTxx_d_humidity); 
				lprintf_P(PSTR("T %0.1f"), DHTxx_d_temperature);
				get_DS3232_temperature();
				lprintf_P(PSTR(",%0.1f  "), DS3232_fahrenheit);
			}
			// update JAC with DHTxx data
			if(bluetooth_connected){
				sprintf_P(tempString, PSTR("%3.1f"), DHTxx_d_temperature);
				jacSetCharString(TEMPERATURE_ID, tempString);
				sprintf_P(tempString, PSTR("%3.1f"), DHTxx_d_humidity);
				jacSetCharString(HUMIDITY_ID, tempString);
			}
		}
		if(INT0_flag){	// DS3232 interrupt, work to do every second
			INT0_flag = false;
			// clear the RTC interrupt bit
			get_reg(CONTROL_STATUS_ADDR, sizeof(CONTROL_STATUS));
			pControlStatus->A1F=0;
			put_reg(CONTROL_STATUS_ADDR, sizeof(CONTROL_STATUS));
			// update the LCD with DS3232 time
			if(LCD_Enabled){
				get_DS3232_datetime();
				lcd_goto_position(1,0);
				lprintf_P(PSTR("%c%c "), DS3232_day[0], DS3232_day[1]);
				lprintf_P(PSTR("%d/%02d/%02d "), DS3232_month, DS3232_date, DS3232_year);
				lprintf_P(PSTR("%02d:%02d:%02d "), DS3232_hours, DS3232_minutes, DS3232_seconds);
			}
			// update JAC with DS3232 date and time
			if(bluetooth_connected){
				sprintf_P(tempString, PSTR("%s "), DS3232_day);
				jacSetCharString(DAY_ID, tempString);
				sprintf_P(tempString, PSTR("%d/%02d/%02d "), DS3232_month, DS3232_date, DS3232_year);
				jacSetCharString(DATE_ID, tempString);
				sprintf_P(tempString, PSTR("%2d:%02d:%02d"), DS3232_hours, DS3232_minutes, DS3232_seconds);
				jacSetCharString(TIME_ID, tempString);
			}
		}
		if(bluetooth_connected){
			if(!bluetooth_msg_visible){
				bluetooth_msg_visible = true;
				showConnected();
			}
		} else {
			if(bluetooth_msg_visible){
				bluetooth_msg_visible = false;
				clearConnected();
			}
		}
	}
}
// --------------------------------------------------------------------------------------------------------
// show the ones and zeros received from the DHTxx (when checksum error)
void showbits(void){
	if(LCD_Enabled){
		lcd_clear_and_home();
		int i;
		for(i=istart;i<istart+8;i++){
			fprintf_P(&lcd_stream, PSTR("%d"), 
				(pulse_width[i]>threshold?1:0)); 
		}
		lcd_goto_position(1,0);
		for(i=istart+8;i<istart+16;i++){
			fprintf_P(&lcd_stream, PSTR("%d"), 
				(pulse_width[i]>threshold?1:0)); 
		}
		lcd_goto_position(2,0);
		for(i=istart+16;i<istart+24;i++){
			fprintf_P(&lcd_stream, PSTR("%d"), 
				(pulse_width[i]>threshold?1:0)); 
		}
		lcd_goto_position(3,0);
		for(i=istart+24;i<istart+32;i++){
			fprintf_P(&lcd_stream, PSTR("%d"), 
				(pulse_width[i]>threshold?1:0)); 
		}
		lcd_goto_position(0,12);
		for(i=istart+32;i<istart+40;i++){
			fprintf_P(&lcd_stream, PSTR("%d"), 
				(pulse_width[i]>threshold?1:0)); 
		}
	}
}

