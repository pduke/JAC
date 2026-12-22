/* JAC - Paul Duke - MIT. PIC18F27Q43 Bluetooth configurator.
 * RC4 pin 15 RX, RC5 pin 16 TX; RC7 pin 18 LED + 330 ohms to GND.
 * Direct PIC registers; same protected configuration as jcalc/jpic.
 */
#include <xc.h>
#include "config.h"
#include <stddef.h>
#pragma config FEXTOSC = OFF
#pragma config RSTOSC = HFINTOSC_64MHZ
#pragma config CLKOUTEN = OFF
#pragma config XINST = OFF
#pragma config WDTE = OFF
#pragma config LVP = ON
#pragma config CP = OFF
#define FOSC 64000000UL
static uint16_t previous;
static uint32_t elapsed, led_start;
static BtStatus mode;
static uint8_t led_phase;
static uint32_t now(void)
{
    uint8_t low=TMR0L;
    uint16_t count=((uint16_t)TMR0H<<8)|low;
    elapsed+=(uint16_t)(count-previous);
    previous=count;
    return elapsed;
}
static void led(uint8_t on)
{
    if (on) LATC|=0x80;
    else LATC&=0x7f;
}
static void service(void)
{
    uint32_t t=now();
    uint32_t interval;
    if (mode==BT_SUCCESS) return;
    if (mode==BT_FAILURE) {
        /* two 100 ms flashes followed by 700 ms dark */
        interval=led_phase==3?700000UL:100000UL;
    } else interval=mode==BT_SEARCH?350000UL:80000UL;
    if ((uint32_t)(t-led_start)>=interval) {
        led_start=t;
        led_phase=(uint8_t)((led_phase+1u)&3u);
        led((uint8_t)((led_phase&1u)==0));
    }
}
void bt_status(BtStatus status)
{
    mode=status; led_phase=0; led_start=now(); led(1);
}
static void wait_us(uint32_t us)
{
    uint32_t start=now();
    while ((uint32_t)(now()-start)<us) service();
}
static void init(void)
{
    INTCON0 &= 0x7f;
    TRISC |= 0xb0;
    ANSELC &= 0x4f;
    LATC |= 0x20; LATC &= 0x7f;
    WPUC |= 0x10;
    PPSLOCK=0x55; PPSLOCK=0xaa; PPSLOCKbits.PPSLOCKED=0;
    RC5PPS=0x20; U1RXPPS=0x14;
    PPSLOCK=0x55; PPSLOCK=0xaa; PPSLOCKbits.PPSLOCKED=1;
    TRISC &= 0x5f;
    T0CON0=0x10; T0CON1=0x44; TMR0H=0; TMR0L=0;
    T0CON0=0x90;
    previous=0; elapsed=0;
}
void bt_set_baud(uint32_t baud)
{
    uint16_t div=(uint16_t)((FOSC+2UL*baud)/(4UL*baud)-1UL);
    U1CON1=0;
    U1CON0=0xb0;
    U1CON2=0;
    U1BRGH=(uint8_t)(div>>8); U1BRGL=(uint8_t)div;
    U1CON1=0x80;
    wait_us(150000UL);
}
bool bt_exchange(const char *cmd, char response[BT_RESPONSE_SIZE])
{
    uint8_t n=0;
    bool good=true;
    uint32_t start=now();
    /* Discard stale bytes, including trailing replies. Bound the wait. */
    while ((uint32_t)(now()-start)<100000UL) {
        if (PIR4bits.U1RXIF) (void)U1RXB;
        if (U1ERRIRbits.RXFOIF) U1ERRIRbits.RXFOIF=0;
        service();
    }
    while (*cmd) {
        start=now();
        while (!PIR4bits.U1TXIF) {
            if ((uint32_t)(now()-start)>100000UL) { response[0]=0; return false; }
            service();
        }
        U1TXB=(uint8_t)*cmd++;
    }
    /* The classic Linvor parser can take up to about a second to
     * respond. Capture the whole reply with no interbyte delay. */
    start=now();
    while ((uint32_t)(now()-start)<1500000UL) {
        if (PIR4bits.U1RXIF) {
            uint8_t err=U1ERRIR&0x0a;
            uint8_t c=U1RXB;
            if (err) { U1ERRIRbits.RXFOIF=0; good=false; }
            else if (n<BT_RESPONSE_SIZE-1 && c!=0) response[n++]=(char)c;
            else good=false;
        }
        service();
    }
    response[n]=0;
    return good;
}
void main(void)
{
    init();
    bt_status(BT_SEARCH);
    wait_us(1500000UL);
    (void)bt_configure();
    for (;;) service(); /* one attempt per power/reset; no repeated writes */
}
