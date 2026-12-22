/* JAC - Paul Duke - MIT. PIC18F27Q43, 3.3 V, native XC8.
 * RC4 pin 15 RX, RC5 pin 16 TX. No application LED.
 * ICSP and fixed safe configuration match the tested jpic heartbeat.
 */
#include <xc.h>
#include "platform.h"
#include "jac-client.h"
#pragma config FEXTOSC = OFF
#pragma config RSTOSC = HFINTOSC_64MHZ
#pragma config CLKOUTEN = OFF
#pragma config XINST = OFF
#pragma config WDTE = OFF
#pragma config LVP = ON
#pragma config CP = OFF

#define UART_DIV ((F_CPU + 2UL*JAC_PIC_BAUD)/(4UL*JAC_PIC_BAUD)-1UL)
static volatile uint8_t rx[256], head, tail, poison, dropping;
static volatile uint16_t epoch;

void __interrupt(irq(IRQ_TMR0)) timer0_isr(void)
{
    PIR3bits.TMR0IF = 0;
    ++epoch;
}
void __interrupt(irq(IRQ_U1RX)) uart1_rx_isr(void)
{
    while (PIR4bits.U1RXIF) {
        uint8_t errors = U1ERRIR & 0x0a;
        uint8_t c = U1RXB;
        uint8_t next = (uint8_t)(head+1u);
        if (errors) {
            U1ERRIRbits.RXFOIF = 0;
            tail = head; poison = 2; dropping = 1;
        } else if (dropping) {
            if (c == '\n') dropping = 0;
        } else if (next == tail) {
            tail = head; poison = 2; dropping = c != '\n';
        } else { rx[head] = c; head = next; }
    }
}
void platform_init(void)
{
    INTCON0 &= 0x5f;             /* globally disabled, single priority */
    TRISC |= 0x30;             /* both UART pins inputs during setup */
    ANSELC &= 0xcf;            /* digital UART pins only */
    LATC |= 0x20;              /* TX idle high */
    WPUC |= 0x10;              /* RX idle high if unplugged */

    PPSLOCK = 0x55;
    PPSLOCK = 0xaa;
    PPSLOCKbits.PPSLOCKED = 0;
    RC5PPS = 0x20;             /* UART1 TX */
    U1RXPPS = 0x14;            /* RC4 UART1 RX */
    PPSLOCK = 0x55;
    PPSLOCK = 0xaa;
    PPSLOCKbits.PPSLOCKED = 1;

    U1CON1 = 0;
    U1CON0 = 0xb0;             /* BRGS=1, TXEN=1, RXEN=1, asynchronous 8-bit */
    U1CON2 = 0;
    U1BRGH = (uint8_t)(UART_DIV >> 8);
    U1BRGL = (uint8_t)UART_DIV;
    U1CON1 = 0x80;
    PIE4bits.U1RXIE = 1;
    TRISC &= 0xdf;             /* RC5 output; RC4 input */

    T0CON0 = 0x10;             /* 16 bit, postscale 1:1 */
    T0CON1 = 0x44;             /* Fosc/4, prescale 1:16 => 1 us */
    TMR0H = 0; TMR0L = 0;
    PIR3bits.TMR0IF = 0;
    PIE3bits.TMR0IE = 1;
    T0CON0 = 0x90;
    INTCON0 |= 0x80;
}
static uint16_t timer0_count(void)
{
    uint8_t low = TMR0L;      /* reading low latches high */
    return ((uint16_t)TMR0H << 8) | low;
}
uint32_t platform_ticks(void)
{
    uint8_t saved = INTCON0 & 0x80;
    INTCON0 &= 0x7f;
    uint16_t hi = epoch, lo = timer0_count();
    if (PIR3bits.TMR0IF) {
        ++hi;
        lo = timer0_count();
    }
    INTCON0 |= saved;
    return ((uint32_t)hi << 16) | lo;
}
int jac_read(void)
{
    uint8_t saved = INTCON0 & 0x80;
    INTCON0 &= 0x7f;
    int result = -1;
    if (poison) { result = poison == 2 ? 0 : '\n'; --poison; }
    else if (head != tail) { result = rx[tail]; ++tail; }
    INTCON0 |= saved;
    return result;
}
int jac_write(uint8_t ch)
{
    while (!PIR4bits.U1TXIF) {}
    U1TXB = ch;
    return 0;
}
