/* JAC - Paul Duke - MIT. First bare-metal PIC18F27Q43 application.
 * RC7 (DIP pin 18): active-high LED via 330 ohms to ground.
 * Timer2 + CCP1, 10-bit hardware PWM; approximate perceptual fade.
 */
#include <xc.h>
#include <stdint.h>

#define _XTAL_FREQ 64000000UL
#pragma config FEXTOSC = OFF
#pragma config RSTOSC = HFINTOSC_64MHZ
#pragma config CLKOUTEN = OFF
#pragma config XINST = OFF
#pragma config WDTE = OFF
#pragma config LVP = ON
#pragma config CP = OFF

static void pwm_init(void)
{
    TRISC |= 0x80;              /* disable pin driver during setup */
    ANSELC &= 0x7f;
    LATC &= 0x7f;
    T2CON = 0;
    T2HLT = 0;                  /* free-running software-controlled timer */
    T2CLKCON = 0x01;            /* Fosc/4 */
    T2PR = 255;
    T2TMR = 0;
    CCPTMRS0bits.C1TSEL = 1;    /* CCP1 uses Timer2 in PWM mode */
    CCPR1H = 0;
    CCPR1L = 0;
    CCP1CON = 0x8c;             /* enable, right-aligned, PWM mode */

    PPSLOCK = 0x55;
    PPSLOCK = 0xaa;
    PPSLOCKbits.PPSLOCKED = 0;
    RC7PPS = 0x15;              /* CCP1 output */
    PPSLOCK = 0x55;
    PPSLOCK = 0xaa;
    PPSLOCKbits.PPSLOCKED = 1;

    T2CON = 0xc0;               /* on, 1:16 prescale, 1:1 postscale */
    TRISC &= 0x7f;
}

static void duty(uint16_t step)
{
    uint16_t value = step * step;
    if (value > 1023u) value = 1023u;
    CCPR1H = (uint8_t)(value >> 8);
    CCPR1L = (uint8_t)value;
}

void main(void)
{
    pwm_init();
    for (;;) {
        for (uint16_t i = 0; i < 32u; ++i) {
            duty(i);
            __delay_ms(25);
        }
        for (uint16_t i = 32; i > 0; --i) {
            duty(i);
            __delay_ms(25);
        }
    }
}
