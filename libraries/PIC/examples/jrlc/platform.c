/* JAC - Paul Duke - MIT. PIC16F18446 two-terminal resistance bench test. */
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
#define TEST_MASK 0xfcu
static uint8_t active_source;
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
    /* LED on RA2 (pin 17), with resistor to real GND, not RC0. */
    ANSELA &= (uint8_t)~0x04;
    LATA &= (uint8_t)~0x04; TRISA &= (uint8_t)~0x04;
    /* Physical 12 RB5 RX, 13 RB4 TX. All TP GPIO start high-Z. */
    TRISC |= TEST_MASK;
    LATC &= (uint8_t)~TEST_MASK;
    ANSELC |= TEST_MASK;
    WPUC &= (uint8_t)~TEST_MASK;
    ANSELB &= (uint8_t)~0x30;
    TRISB |= 0x30; LATB |= 0x10; WPUB &= (uint8_t)~0x30;
    PPSLOCK=0x55; PPSLOCK=0xaa; PPSLOCKbits.PPSLOCKED=0;
    RX1PPS=0x0d; RB4PPS=0x0f;
    RC2PPS=0; RC3PPS=0; RC4PPS=0; RC5PPS=0;
    RC6PPS=0; RC7PPS=0;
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
    ADREF=0;
    ADCLK=31; /* Fosc / (2 * (31 + 1)) = 500 kHz at 32 MHz */
    ADCON0=0x84; /* on, Fosc-derived clock, right justified */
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


static void delay_us(uint32_t us)
{
    uint32_t t=platform_ticks();
    while (platform_ticks()-t<us) {}
}
void probe_idle(void)
{
    /* Drop the limited source before releasing the low-side return. */
    if (active_source) {
        LATC &= (uint8_t)~active_source;
        delay_us(2000);
        active_source=0;
    }
    TRISC |= TEST_MASK;
    LATC &= (uint8_t)~TEST_MASK;
    LATA &= (uint8_t)~0x04;
}
static int adc_sample(void)
{
    delay_us(150);
    ADCON0 |= 1;
    uint32_t t=platform_ticks();
    while (ADCON0 & 1) {
        if (platform_ticks()-t>2000UL) {
            ADCON0=0x84; return -1;
        }
    }
    return (int)(uint16_t)(((uint16_t)ADRESH<<8)|ADRESL);
}
static int adc(uint8_t channel)
{
    ADPCH=channel;
    return adc_sample();
}
static int adc_trace(uint8_t channel,uint16_t *values)
{
    ADPCH=channel; /* select exactly once for each group */
    for (uint8_t i=0;i<TRACE_COUNT;i++) {
        int v=adc_sample();
        if (v<0) return -1;
        values[i]=(uint16_t)v;
    }
    return 0;
}
int probe_read(uint8_t range, uint8_t reverse, Probe *p, ProbeTrace *trace)
{
    /* Resistance-only prototype: test discharged, out-of-circuit resistors.
       Never drive the two direct measurement pins against one another. */
    probe_idle();
    LATA |= 0x04;
    TRISC &= (uint8_t)~0x50u; /* both 673-ohm pins low */
    delay_us(3000);
    int a=adc(0x13), b=adc(0x12);
    if (a<0 || b<0) { probe_idle(); return -1; }
    if (a>4 || b>4) { probe_idle(); return -2; }
    TRISC |= TEST_MASK;
    /* TP1 RC3, TP2 RC2; source on RC4/RC5 or RC6/RC7. */
    uint8_t sink=reverse?0x08u:0x04u;
    uint8_t source=reverse?(range?0x80u:0x40u):(range?0x20u:0x10u);
    uint8_t src_ch=reverse?(range?0x17u:0x16u):(range?0x15u:0x14u);
    TRISC &= (uint8_t)~sink;
    LATC |= source;
    active_source=source;
    TRISC &= (uint8_t)~source;
    delay_us(range?10000UL:1500UL);
    /* Actual pad voltage of source AND return removes GPIO drop. */
    int status=adc_trace(src_ch,trace->source);
    if (!status) status=adc_trace(reverse?0x12u:0x13u,trace->high);
    if (!status) status=adc_trace(reverse?0x13u:0x12u,trace->low);
    probe_idle();
    if (status) return -1;
    /* Preserve single-reading calculation; no filtering or averaging. */
    p->source=trace->source[0]; p->high=trace->high[0]; p->low=trace->low[0];
    return 0;
}

int probe_references(ProbeTrace *trace)
{
    /* Same ADC reference and clock as the resistance measurements.
       No external pin is driven. Keep the activity LED state comparable. */
    probe_idle();
    LATA |= 0x04;
    FVRCON=0x81; /* FVR enabled, ADC buffer 1x = 1.024 V */
    delay_us(5000); /* RDY is not a reliable settling indication on this part */
    int status=adc_trace(0x3eu,trace->source); /* FVR buffer 1 */
    if (!status) {
        FVRCON=0x82; /* ADC buffer 2x = 2.048 V */
        delay_us(5000);
        status=adc_trace(0x3eu,trace->high);
    }
    if (!status) status=adc_trace(0x3bu,trace->low); /* internal AVSS */
    FVRCON=0;
    probe_idle();
    return status;
}
