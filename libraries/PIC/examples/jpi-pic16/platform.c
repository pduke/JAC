/* JAC - Paul Duke - MIT. PIC16F18446 EUSART1 and 1 MHz Timer0. */
#include <xc.h>
#include "platform.h"
#include "jac-client.h"

/* Same approved profile as the working PWM heartbeat. */
#pragma config FEXTOSC = OFF
#pragma config RSTOSC = HFINT1
#pragma config WDTE = OFF
#pragma config LVP = ON
#pragma config CP = OFF

#define UART_DIV ((F_CPU + 2UL*JAC_PIC_BAUD)/(4UL*JAC_PIC_BAUD)-1UL)
#define RX_MASK 127u
static volatile uint8_t rx[128], head, tail, poison, dropping;
static volatile uint16_t epoch;

void __interrupt() platform_isr(void)
{
    if (PIR0 & 0x20) {
        PIR0 &= (uint8_t)~0x20;
        ++epoch;
    }
    while (PIR3 & 0x20) {
        uint8_t status = RC1STA;
        uint8_t c = RC1REG;
        uint8_t next = (head+1u)&RX_MASK;
        if (status & 0x06) {
            if (status & 0x02) {
                RC1STA &= (uint8_t)~0x10;
                RC1STA |= 0x10;
            }
            tail=head; poison=2; dropping=1;
        } else if (dropping) {
            if (c=='\n') dropping=0;
        } else if (next==tail) {
            tail=head; poison=2; dropping=c!='\n';
        } else {
            rx[head]=c; head=next;
        }
    }
}
void platform_init(void)
{
    INTCON &= 0x3f;
    /* Same internal clock selection as the verified heartbeat. */
    OSCFRQ = 0x06;
    OSCCON1 = 0x60;
    /* Keep the LED off; neither ICSP pin becomes an output. */
    ANSELA &= (uint8_t)~0x04;
    ANSELC &= (uint8_t)~0x01;
    LATA &= (uint8_t)~0x04; LATC &= (uint8_t)~0x01;
    TRISA &= (uint8_t)~0x04; TRISC &= (uint8_t)~0x01;
    /* Physical pin 12 RB5 = RX, pin 13 RB4 = TX. */
    ANSELB &= (uint8_t)~0x30;
    TRISB |= 0x20; LATB |= 0x10;
    PPSLOCK=0x55; PPSLOCK=0xaa; PPSLOCKbits.PPSLOCKED=0;
    RX1PPS=0x0d; RB4PPS=0x0f;
    PPSLOCK=0x55; PPSLOCK=0xaa; PPSLOCKbits.PPSLOCKED=1;
    TRISB &= (uint8_t)~0x10;
    BAUD1CON = 0x08; /* BRG16 */
    TX1STA = 0x24;   /* TXEN, BRGH, asynchronous */
    SP1BRGH = (uint8_t)(UART_DIV >> 8);
    SP1BRGL = (uint8_t)UART_DIV;
    RC1STA = 0x90;   /* SPEN, CREN */
    PIE3 |= 0x20;
    T0CON0 = 0x10;
    T0CON1 = 0x43;   /* Fosc/4 / 8 = nominal 1 MHz */
    TMR0H=0; TMR0L=0;
    PIR0 &= (uint8_t)~0x20;
    PIE0 |= 0x20;
    T0CON0=0x90;
    INTCON |= 0xc0;
}
static uint16_t timer0_count(void)
{
    uint8_t lo=TMR0L;
    return ((uint16_t)TMR0H << 8) | lo;
}
uint32_t platform_ticks(void)
{
    uint8_t saved=INTCON & 0x80;
    INTCON &= 0x7f;
    uint16_t hi=epoch, lo=timer0_count();
    if (PIR0 & 0x20) { ++hi; lo=timer0_count(); }
    INTCON |= saved;
    return ((uint32_t)hi << 16) | lo;
}
int jac_read(void)
{
    uint8_t saved=INTCON & 0x80;
    INTCON &= 0x7f;
    int result=-1;
    if (poison) { result=poison==2?0:'\n'; --poison; }
    else if (head!=tail) { result=rx[tail]; tail=(tail+1u)&RX_MASK; }
    INTCON |= saved;
    return result;
}
int jac_write(uint8_t ch)
{
    while (!(PIR3 & 0x10)) {}
    TX1REG=ch;
    return 0;
}
