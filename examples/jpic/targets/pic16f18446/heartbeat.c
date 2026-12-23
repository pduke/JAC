/* JAC - Paul Duke - MIT. PIC16F18446 hardware PWM heartbeat.
 * RA2 pin 17 -> 330 ohms -> LED anode, cathode -> RC0 pin 16 (LOW).
 * 32 MHz HFINTOSC, PWM6 from Timer2 via PPS. */
#include <xc.h>
#define _XTAL_FREQ 32000000UL
#pragma config FEXTOSC = OFF
#pragma config RSTOSC = HFINT1
#pragma config WDTE = OFF
#pragma config LVP = ON
#pragma config CP = OFF

int main(void) {
    OSCFRQ=0x06;
    OSCCON1=0x60;
    ANSELA &= (unsigned char)~0x04;
    ANSELC &= (unsigned char)~0x01;
    LATC &= (unsigned char)~0x01;
    TRISC &= (unsigned char)~0x01;
    TRISA |= 0x04;
    PPSLOCK=0x55; PPSLOCK=0xaa; PPSLOCKbits.PPSLOCKED=0;
    RA2PPS=0x0d;
    PPSLOCK=0x55; PPSLOCK=0xaa; PPSLOCKbits.PPSLOCKED=1;
    CCPTMRS1=0x14;
    PWM6CON=0;
    PWM6DCH=0; PWM6DCL=0;
    T2CON=0;
    T2HLT=0;
    T2CLKCON=0x01; /* Fosc/4 */
    T2TMR=0; T2PR=249;
    T2CON=0xd0; /* on, 1:32 prescale -> 1kHz */
    PWM6CON=0x80;
    TRISA &= (unsigned char)~0x04;
    for (;;) {
        for (unsigned duty=0;duty<=250;++duty) {
            PWM6DCH=(unsigned char)duty;
            __delay_ms(3);
        }
        for (unsigned duty=250;duty>0;--duty) {
            PWM6DCH=(unsigned char)duty;
            __delay_ms(3);
        }
    }
}
