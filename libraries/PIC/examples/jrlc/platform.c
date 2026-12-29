/* JAC - Paul Duke - MIT. PIC16F18446 EUSART1, Timer0 and SMT1 RC timing. */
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
    SMT1WINPPS=0x14; /* RC4 digital pad starts the SMT */
    RC4PPS=0; RC5PPS=0; /* GPIO latches, not peripheral outputs */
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
    /* RC4 pin 6 drives the 1k + Rx; RC3 pin 7 senses C to ground. */
    /* RC5 pin 5: independent discharge through 460.2 ohms.
       Latch is LOW for discharge, HIGH for precharge; analog mode disables its digital receiver
       during charging. Weak pull-ups off; no peripheral output. */
    LATC &= (uint8_t)~0x30;
    ANSELC = (ANSELC & (uint8_t)~0x10) | 0x28;
    WPUC &= (uint8_t)~0x38;
    TRISC = (TRISC | 0x08) & (uint8_t)~0x30;
    /* DAC reference is AVDD/AVSS, code 20/32, internal output only.
       Comparator + = DAC, - = RC3, invert to get rising threshold edge. */
    DAC1CON1=20;
    DAC1CON0=0x80;
    CM1CON0=0;
    CM1CON1=0;
    CM1PCH=5;
    CM1NCH=3;
    CM1CON0=0x90;
    /* SMT time-of-flight: window RC4 via PPS, signal C1OUT.
       Fosc/4 = 8 MHz, no prescale. Single capture, stop at period. */
    SMT1CON0=0;
    SMT1CON1=0x06;
    SMT1CLK=0;
    SMT1WIN=0;
    SMT1SIG=0x0f;
    SMT1PRL=0xff; SMT1PRH=0xff; SMT1PRU=0xff;
    PIE8 &= (uint8_t)~7;
    PIR8 &= (uint8_t)~7;
    SMT1CON0=0xa0;
    /* ADC is used only before timing, to confirm discharge. */
    ADPCH=0x13;
    ADREF=0;
    ADCON0=0x94; /* on, FRC, right justified, single conversion */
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

void rc_stop(void)
{
    SMT1CON1=0x06;
    LATC &= (uint8_t)~0x30; /* excitation LOW, discharge latch LOW */
    TRISC &= (uint8_t)~0x30; /* restore RC4 LOW and RC5 sink */
}
void rc_precharge(void)
{
    SMT1CON1=0x06;
    TRISC |= 0x10; /* float RC4: unknown resistance cannot load precharge */
    LATC |= 0x20;  /* RC5 drives HIGH via 460.2 ohm resistor */
    TRISC &= (uint8_t)~0x20;
}
void rc_start(void)
{
    TRISC |= 0x20; /* release discharge path before exciting RC4 */
    SMT1CON1=0x06;
    /* Silicon errata: disable SMT while manually writing its counter. */
    SMT1CON0=0x20;
    SMT1TMRL=0; SMT1TMRH=0; SMT1TMRU=0;
    PIR8 &= (uint8_t)~7;
    SMT1CON0=0xa0;
    SMT1CON1=0x86; /* arm; window must still be low */
    /* Allow SMT input synchronizer to arm before the rising GPIO edge. */
    uint32_t t=platform_ticks();
    while (platform_ticks()-t<4u) {}
    LATC |= 0x10;
}
int rc_capture(uint32_t *ticks)
{
    if (PIR8 & 2) {
        SMT1CON1=0x06;
        *ticks=((uint32_t)SMT1CPRU<<16) |
               ((uint32_t)SMT1CPRH<<8) | SMT1CPRL;
        return 1;
    }
    if (PIR8 & 1) return -1;
    return 0;
}
int rc_adc(void)
{
    /* ADC sample only outside timed charge; allow acquisition. */
    uint32_t t=platform_ticks();
    while (platform_ticks()-t<40u) {}
    ADCON0 |= 1;
    t=platform_ticks();
    while (ADCON0 & 1) {
        if (platform_ticks()-t>2000u) {
            ADCON0=0x94;
            return -1;
        }
    }
    return ((uint16_t)ADRESH<<8)|ADRESL;
}
