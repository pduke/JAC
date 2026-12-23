/* JAC - Paul Duke - MIT. PIC24FJ64GA002 hardware PWM heartbeat.
 * Physical pin 18 (RB9/RP9), resistor and LED to ground.
 * FRCPLL: nominal 32 MHz oscillator, 16 MHz instruction clock.
 */
#include <xc.h>
#define FCY 16000000UL
#include <libpic30.h>
/* Exact approved profile shared with the programmer (DS39881E CW1/CW2).
 * JTAG and WDT off; PGx1, no protection; FRCPLL, no primary oscillator. */
_CONFIG1(0x3f7f);
_CONFIG2(0x79ff);

int main(void) {
    CLKDIVbits.RCDIV=0;
    AD1PCFG=0xffff;
    LATBbits.LATB9=0;
    TRISBbits.TRISB9=0;
    __builtin_write_OSCCONL(OSCCON & 0xbf);
    RPOR4bits.RP9R=18; /* OC1 */
    __builtin_write_OSCCONL(OSCCON | 0x40);
    T2CON=0;
    TMR2=0;
    PR2=1999; /* 1 kHz, Fcy/8 */
    T2CONbits.TCKPS=1;
    OC1CON=0; OC1R=0; OC1RS=0;
    OC1CON=6; /* Timer2, PWM no fault input */
    T2CONbits.TON=1;
    for (;;) {
        for (unsigned duty=0;duty<=2000;duty+=10) {
            OC1RS=duty;
            __delay_ms(4);
        }
        for (unsigned duty=2000;duty>0;duty-=10) {
            OC1RS=duty;
            __delay_ms(4);
        }
    }
}
