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
    /* RB7 (pin 10) carries the new 330.3-ohm TP2 branch.
     * Idle and all R/C measurements leave it disconnected. */
    TRISB |= 0x80; LATB &= (uint8_t)~0x80; WPUB &= (uint8_t)~0x80;
    ANSELB |= 0x80;
    ANSELB &= (uint8_t)~0x30;
    TRISB |= 0x30; LATB |= 0x10; WPUB &= (uint8_t)~0x30;
    PPSLOCK=0x55; PPSLOCK=0xaa; PPSLOCKbits.PPSLOCKED=0;
    RX1PPS=0x0d; RB4PPS=0x0f;
    RC2PPS=0; RC3PPS=0; RC4PPS=0; RC5PPS=0;
    RC6PPS=0; RC7PPS=0; RB7PPS=0;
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
    TRISB |= 0x80; LATB &= (uint8_t)~0x80;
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

/* First C bench test, known unpowered nonpolar capacitor ONLY.
 * Forward charge via RC4 / 673 or RC5 / 467.9 k; RC2 is the return.
 * Discharge through 673-ohm resistance, never short a capacitor
 * directly using two GPIO output drivers. */
static int cap_discharge(uint16_t *high,uint16_t *low,uint8_t grounded)
{
    /* After a forward charge retain the existing TP2 ground until TP1
     * has drained through 673 ohms. Floating the return prematurely
     * could push the low terminal below ground. */
    if(!grounded) probe_idle();
    LATA |= 0x04;
    TRISC &= (uint8_t)~(grounded?0x10u:0x50u);
    uint32_t start=platform_ticks();
    do {
        int a=adc(0x13), b=adc(0x12);
        if(a<0 || b<0) { probe_idle(); return -1; }
        *high=(uint16_t)a; *low=(uint16_t)b;
        if(a<=4 && b<=4) { probe_idle(); return 0; }
    } while(platform_ticks()-start<1000000UL);
    probe_idle(); return -2;
}
/* Condition via the low resistor, with a known discharged capacitor.
 * Keep the return grounded for both charge and subsequent drain. */
static int cap_condition(CapProbe *p)
{
    uint16_t low;
    LATC &= (uint8_t)~0x14u;
    TRISC &= (uint8_t)~0x14u; /* RC4 source low, RC2 return low */
    LATA |= 0x04;
    uint32_t start=platform_ticks();
    LATC |= 0x10u; active_source=0x10u;
    int rc=-4;
    do {
        int v=adc(0x13);
        if(v<0) { rc=-1; break; }
        p->pre_adc=(uint16_t)v;
        if(v>=4090) { rc=0; break; } /* >99.8% of ADC full scale */
    } while(platform_ticks()-start<1000000UL);
    p->pre_us=platform_ticks()-start;
    /* Even an incomplete or faulted precharge must be discharged. */
    LATC &= (uint8_t)~0x10u; active_source=0;
    start=platform_ticks();
    int drained=cap_discharge(&p->pre_drain_adc,&low,1);
    p->pre_drain_us=platform_ticks()-start;
    if(drained) return drained;
    return rc;
}
int probe_capacitance(uint8_t range,CapProbe *p)
{
    if(range>1u) return -1;
    uint8_t source=range?0x20u:0x10u;
    uint8_t source_pps=range?0x15u:0x14u;
    uint16_t low;
    int rc=cap_discharge(&p->initial_high,&p->initial_low,0);
    if(rc) return rc;
    rc=cap_condition(p);
    if(rc) return rc;
    /* Reuse the bench-proven comparator / time-of-flight settings.
     * The selected source pad is a digital SMT window during capture; restore analog
     * configuration before any later resistance measurement. */
    ANSELC &= (uint8_t)~source;
    SMT1WINPPS=source_pps;
    if(SMT1WINPPS!=source_pps) { ANSELC |= source; return -1; }
    TRISC &= (uint8_t)~(source|0x04u); /* source held low, TP2 low */
    LATA |= 0x04;
    DAC1CON1=20;
    DAC1CON0=0x80; /* internal DAC, AVDD / AVSS */
    CM1CON0=0; CM1CON1=0;
    CM1PCH=5; CM1NCH=3; /* DAC vs RC3 (TP1) */
    CM1CON0=0x90; /* inverted comparator: rising edge on charge */
    delay_us(100);
    SMT1CON0=0;
    SMT1CON1=0x06; /* time of flight, single acquisition */
    SMT1CLK=0; SMT1WIN=0; SMT1SIG=0x0f; /* Fosc/4, PPS, C1OUT */
    SMT1PRL=0xff; SMT1PRH=0xff; SMT1PRU=0xff;
    SMT1TMRL=0; SMT1TMRH=0; SMT1TMRU=0;
    PIE8 &= (uint8_t)~7; PIR8 &= (uint8_t)~7;
    SMT1CON0=0xa0; SMT1CON1=0x86;
    delay_us(4);
    uint32_t start=platform_ticks();
    LATC |= source;
    active_source=source;
    rc=-3;
    do {
        if(PIR8 & 2) {
            p->ticks=((uint32_t)SMT1CPRU<<16) |
                     ((uint32_t)SMT1CPRH<<8) | SMT1CPRL;
            rc=0; break;
        }
        if(PIR8 & 1) break;
    } while(platform_ticks()-start<2200000UL);
    SMT1CON1=0x06; SMT1CON0=0;
    CM1CON0=0; DAC1CON0=0;
    /* ADC read is deliberately after capture; not part of timing. */
    if(!rc) {
        int v=adc(0x13);
        if(v<0) rc=-1; else p->charged_adc=(uint16_t)v;
    }
    /* End the excitation before selecting the discharge path. */
    LATC &= (uint8_t)~source;
    TRISC |= source; active_source=0;
    ANSELC |= source;
    int drained=cap_discharge(&p->drained_adc,&low,1);
    if(drained) return drained;
    return rc;
}

/* First L diagnostic: removable 1N5819 across TP1/TP2 is REQUIRED
 * (cathode TP1, anode TP2). Never reverse excitation with diode fitted.
 * TP1/RC3 direct source, TP2/RC2 sense, RC6/673 or RB7/330.3 ohms to low.
 * Only one return is active; keep it active during decay. */
int probe_inductance(uint8_t range,IndProbe *p)
{
    if(range>JRLC_L_DIAG_RANGE) return -1;
    int rc=cap_discharge(&p->initial_high,&p->initial_low,0);
    if(rc) return rc;
    ANSELC &= (uint8_t)~0x08u;
    SMT1WINPPS=0x13; /* RC3 source pad */
    if(SMT1WINPPS!=0x13) { ANSELC |= 0x08u; return -1; }
    LATC &= (uint8_t)~0x48u;
    TRISC &= (uint8_t)~0x08u; /* direct source held low */
    if(range) {
        LATB &= (uint8_t)~0x80u;
        TRISB &= (uint8_t)~0x80u; /* RB7, 330.3-ohm return */
    } else TRISC &= (uint8_t)~0x40u; /* RC6, 673-ohm return */
    LATA |= 0x04;
    DAC1CON1=range==JRLC_L_DIAG_RANGE?JRLC_L_DIAG_DAC:JRLC_L_DAC;
    DAC1CON0=0x80;
    CM1CON0=0; CM1CON1=0;
    CM1PCH=5; CM1NCH=2; /* DAC vs RC2 (TP2), rising current */
    CM1CON0=0x90;
    delay_us(100);
    SMT1CON0=0;
    SMT1CON1=0x06;
    SMT1CLK=1; SMT1WIN=0; SMT1SIG=0x0f; /* Fosc (32 MHz), PPS, C1OUT */
    SMT1PRL=0xff; SMT1PRH=0xff; SMT1PRU=0xff;
    SMT1TMRL=0; SMT1TMRH=0; SMT1TMRU=0;
    PIE8 &= (uint8_t)~7; PIR8 &= (uint8_t)~7;
    SMT1CON0=0xa0; SMT1CON1=0x86;
    delay_us(4);
    uint32_t start=platform_ticks();
    LATC |= 0x08u; active_source=0x08u;
    rc=-3;
    do {
        if(PIR8 & 2) {
            p->ticks=((uint32_t)SMT1CPRU<<16) |
                     ((uint32_t)SMT1CPRH<<8) | SMT1CPRL;
            rc=0; break;
        }
        if(PIR8 & 1) break;
    } while(platform_ticks()-start<20000UL);
    SMT1CON1=0x06; SMT1CON0=0;
    CM1CON0=0; DAC1CON0=0;
    /* Collect post-capture voltages only on a valid capture; they are
     * not sampled at the comparator crossing. The selected resistor
     * limits excitation even for a shorted DUT. */
    ANSELC |= 0x08u;
    if(!rc) {
        delay_us(3000);
        int a=adc(0x13), b=adc(0x12), c=adc(range?0x0fu:0x16u);
        if(a<0 || b<0 || c<0) rc=-1;
        else { p->source=(uint16_t)a; p->sense=(uint16_t)b; p->sink=(uint16_t)c; }
    }
    /* Switch the source LOW, never directly to high impedance.
     * Flyback diode circulates current; the selected return remains
     * connected while the ADC checks that both nodes return near zero. */
    LATC &= (uint8_t)~0x08u; active_source=0;
    start=platform_ticks();
    int drained=-2;
    do {
        int a=adc(0x13), b=adc(0x12);
        if(a<0 || b<0) { drained=-1; break; }
        p->final_high=(uint16_t)a; p->final_low=(uint16_t)b;
        if(a<=4 && b<=4) { drained=0; break; }
    } while(platform_ticks()-start<1000000UL);
    p->drain_us=platform_ticks()-start;
    /* On abnormal decay, retain both low drive states for an extra
     * second; the physical diode provides a closed flyback loop. */
    if(drained) delay_us(1000000UL);
    probe_idle();
    return drained?drained:rc;
}
