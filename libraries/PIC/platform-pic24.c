/* JAC - Paul Duke - MIT. PIC24FJ64GA002 UART1/Timer1. */
#include <xc.h>
#include "platform.h"
#include "jac-client.h"

_CONFIG1(0x3f7f);
_CONFIG2(0x79ff);

#define FCY (F_CPU/2UL)
#define UART_DIV ((FCY + 2UL*JAC_PIC_BAUD)/(4UL*JAC_PIC_BAUD)-1UL)
static volatile uint8_t rx[256], head, tail, poison, dropping;
/* Timer1 clock: Fcy/8 = 2 MHz; overflow every 32768 us. */
static volatile uint32_t timer_base;

void __attribute__((interrupt, no_auto_psv)) _T1Interrupt(void)
{
    _T1IF=0;
    timer_base += 32768UL;
}

void __attribute__((interrupt, no_auto_psv)) _U1RXInterrupt(void)
{
    _U1RXIF=0;
    if (U1STAbits.OERR) {
        U1STAbits.OERR=0;
        tail=head; poison=2; dropping=1;
    }
    while (U1STAbits.URXDA) {
        uint8_t errors=U1STAbits.FERR || U1STAbits.PERR;
        uint8_t c=(uint8_t)U1RXREG;
        uint8_t next=(uint8_t)(head+1u);
        if (errors) { tail=head; poison=2; dropping=1; }
        else if (dropping) { if (c=='\n') dropping=0; }
        else if (next==tail) { tail=head; poison=2; dropping=c!='\n'; }
        else { rx[head]=c; head=next; }
    }
}
void platform_init(void)
{
    CLKDIVbits.RCDIV=0;
    AD1PCFG=0xffff;
    /* PDIP pin 15 RP6 = RX, pin 16 RP7 = TX. */
    LATBbits.LATB7=1;
    TRISBbits.TRISB6=1;
    TRISBbits.TRISB7=0;
    __builtin_write_OSCCONL(OSCCON & 0xbf);
    RPOR3bits.RP7R=3; /* U1TX */
    RPINR18bits.U1RXR=6;
    __builtin_write_OSCCONL(OSCCON | 0x40);
    U1MODE=0; U1STA=0;
    U1MODEbits.BRGH=1;
    U1BRG=(uint16_t)UART_DIV;
    _U1RXIF=0; _U1RXIE=1;
    U1MODEbits.UARTEN=1;
    U1STAbits.UTXEN=1;

    T1CON=0; TMR1=0; PR1=0xffff;
    T1CONbits.TCKPS=1;
    _T1IF=0; _T1IE=1;
    T1CONbits.TON=1;
}
uint32_t platform_ticks(void)
{
    uint8_t saved=_T1IE;
    _T1IE=0;
    uint32_t base=timer_base;
    uint16_t count=TMR1;
    if (_T1IF) { base+=32768UL; count=TMR1; }
    _T1IE=saved;
    return base + ((uint32_t)count>>1);
}
int jac_read(void)
{
    uint8_t saved=_U1RXIE;
    _U1RXIE=0;
    int result=-1;
    if (poison) { result=poison==2?0:'\n'; --poison; }
    else if (head!=tail) { result=rx[tail]; ++tail; }
    _U1RXIE=saved;
    return result;
}
int jac_write(uint8_t ch)
{
    while (U1STAbits.UTXBF) {}
    U1TXREG=ch;
    return 0;
}
