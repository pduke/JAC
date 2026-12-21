/* JAC - Paul Duke - MIT; host-only mock registers. */
#ifndef MOCK_IO_H
#define MOCK_IO_H
#include <stdint.h>
#define _BV(x) (1u << (x))
extern volatile uint8_t UCSR0A,UCSR0B,UCSR0C,UBRR0H,UBRR0L,UDR0;
extern volatile uint8_t DDRB,PORTB,TCCR0A,TCCR0B,TCNT0,OCR0A,TIFR0,TIMSK0;
enum { U2X0=1,UPE0=2,DOR0=3,FE0=4,UDRE0=5,RXEN0=4,TXEN0=3,RXCIE0=7,UCSZ01=2,UCSZ00=1,PB5=5,WGM01=1,OCF0A=1,OCIE0A=1,CS02=2,CS01=1,CS00=0 };
extern volatile uint8_t DDRD,PORTD,PIND,TCCR1A,TCCR1B;
extern volatile uint16_t OCR1A;
enum { PD2=2,PB1=1,WGM10=0,WGM12=3,COM1A1=7,CS11=1,CS10=0 };
extern volatile uint8_t SPCR,SPSR,SPDR;
enum { PB2=2,PB3=3,PB4=4,SPE=6,MSTR=4,SPR1=1,SPR0=0,SPIF=7 };
extern volatile uint8_t TWBR,TWSR,TWCR,TWDR;
enum { TWINT=7,TWEA=6,TWSTA=5,TWSTO=4,TWEN=2,TWIE=0 };
#endif
