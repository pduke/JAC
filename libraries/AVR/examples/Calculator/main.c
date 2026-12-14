/* JAC - JSON Automation Console
 * File: main.c
 * Description: Bare-metal AVR scientific calculator UI and platform services.
 * Author: Paul Duke
 * Created: 2026-12-13
 * SPDX-License-Identifier: MIT
 */
#include "calculator.h"
#include "benchmark-pi.h"
#include "jac-client.h"
#include "jac-uart.h"
#include <avr/io.h>
#include <avr/interrupt.h>
#include <avr/pgmspace.h>
#include <util/atomic.h>
#include <stdlib.h>
#include <math.h>
#include <float.h>
#include <string.h>
#ifdef CALC_STACK_CHECK
/* No heap allocation is used by this application. */
extern char __heap_start;
static inline __attribute__((always_inline)) void stack_paint(void) {
    uintptr_t top = SP;
    for (uintptr_t p=(uintptr_t)&__heap_start; p+16u<top; ++p)
        *(volatile uint8_t *)p=(uint8_t)(p ^ 0xA5u);
}
static uint16_t stack_gap(void) {
    uintptr_t p=(uintptr_t)&__heap_start, start=p;
    uintptr_t top=SP;
    while (p+16u<top && *(volatile uint8_t *)p==(uint8_t)(p ^ 0xA5u)) ++p;
    return (uint16_t)(p-start);
}
#endif
#if defined(__AVR_ATmega168__)
#define CALC_NAME "BM168"
#else
#define CALC_NAME "BM328"
#endif
#define DISPLAY 1
#define TIMING 2
#define KEY_BASE 100
#define PI_RESULT 3
#define PI_TIME 4
enum { K_BENCH=K_INFO+1, K_PI10, K_PI25, K_PI50 };
static Calculator calc;
static bool ready, paintPending, infoPage;
static uint8_t queue[8], head, tail;
static bool timed, piPage;
static uint8_t piSelected;
static char piResult[PI_MAX+3];
static uint32_t piElapsed;
static uint32_t lastProbe, elapsed;
static volatile uint16_t overflows;
ISR(TIMER1_OVF_vect) { ++overflows; }
static uint32_t timer(void) {
    uint16_t hi, lo;
    ATOMIC_BLOCK(ATOMIC_RESTORESTATE) {
        hi = overflows; lo = TCNT1;
        if (TIFR1 & _BV(TOV1)) { ++hi; lo = TCNT1; }
    }
    return ((uint32_t)hi << 16) | lo;
}
static void send(void) { jac_send(); jac_poll(); }
static void line(void) { jac_newline(); send(); }
static void keyline(void) { jac_newline(); jac_weight(1); send(); jac_addspace(); jac_height_P(PSTR("2")); send(); }
static void button(uint8_t key, const char *label, const char *color) {
    jac_addbutton_P(KEY_BASE+key,label); jac_weight(1); jac_valign_P(PSTR("FILL")); jac_size_P(JAC_LARGE);
    jac_fgcolor_P(PSTR("FFFFFF")); jac_bgcolor_P(color); send();
}
#define NUM(k,s) button(k,PSTR(s),PSTR("354252"))
#define OP(k,s) button(k,PSTR(s),PSTR("805322"))
#define SCI(k,s) button(k,PSTR(s),PSTR("254F70"))
static void update(void) {
    char buf[24];
    if (calc.error) jac_settext_P(DISPLAY,PSTR("Error"));
    else if (calc.entering) jac_settext(DISPLAY,calc.entry);
    else {
        double a = fabs(calc.value);
        if (a == 0) jac_settext_P(DISPLAY,PSTR("0"));
        else {
            if (a >= 0.0001 && a < 1000000) {
                int places = 6-(int)floor(log10(a));
                dtostrf(calc.value,0,(unsigned char)places,buf);
                char *p = buf; while (*p) ++p;
                if (places) { while (p > buf && p[-1]=='0') *--p=0; if (p>buf && p[-1]=='.') *--p=0; }
            } else dtostre(calc.value,buf,6,0);
            jac_settext(DISPLAY,buf);
        }
    }
    send();
    if (timed) { dtostrf((double)elapsed * (8000000.0 / F_CPU),0,2,buf); jac_settext(TIMING,buf); }
    else jac_settext_P(TIMING,PSTR("—"));
    send();
    jac_setbutton_P(KEY_BASE+K_MODE,calc.radians?PSTR("RAD"):PSTR("DEG")); send();
}
static void info_text(const char *s) {
    jac_addtext_P(0,s); jac_weight(1); jac_gravity_P(JAC_CENTER); send(); line();
}
static void info_value(const char *s) {
    jac_addtext(0,s); jac_weight(1); jac_gravity_P(JAC_CENTER); send(); line();
}
static void clock_mhz(char *buf) {
    dtostrf((double)F_CPU/1000000.0,0,4,buf);
    char *end=buf; while (*end) ++end;
    while (end>buf && end[-1]=='0') *--end=0;
    if (end>buf && end[-1]=='.') *--end=0;
    strcat_P(buf,PSTR(" MHz"));
}
static void paint_info(void) {
    jac_blank(); send();
    info_text(PSTR(CALC_NAME " Hardware information"));
#if defined(__AVR_ATmega168__)
    info_text(PSTR("ATmega168 | Flash 16 KiB | SRAM 1 KiB"));
#else
    info_text(PSTR("ATmega328P | Flash 32 KiB | SRAM 2 KiB"));
#endif
    info_text(PSTR("8-bit AVR | Software floating point"));
    char buf[24];
    info_text(PSTR("Configured CPU clock"));
    clock_mhz(buf); info_value(buf);
    info_text(PSTR("Double: bits / guaranteed decimal digits"));
    ultoa(sizeof(double)*8,buf,10);
    strcat_P(buf,PSTR(" / "));
    ultoa(DBL_DIG,buf+strlen(buf),10); info_value(buf);
    info_text(PSTR("UART baud"));
    ultoa(BAUD,buf,10); info_value(buf);
    info_text(PSTR("Timer1 | CPU clock / 8"));
    info_text(PSTR("JAC 1.0 | Calculator Update 10"));
#ifdef CALC_STACK_CHECK
    info_text(PSTR("Unused SRAM (bytes)"));
    ultoa(stack_gap(),buf,10); info_value(buf);
#endif
    SCI(K_INFO,"Back to calculator"); line();
}
static void pi_update(void) {
    char buf[24];
    jac_settext(PI_RESULT,piResult); send();
    for (uint8_t k=K_PI10; k<=K_PI50; ++k) {
        jac_setstyle(KEY_BASE+k); jac_bgcolor_P(k==piSelected?PSTR("28764A"):PSTR("254F70")); send();
    }
    if (*piResult) {
        dtostrf((double)piElapsed*(8000000.0/F_CPU),0,2,buf);
        jac_settext(PI_TIME,buf); send();
    }
}
static void paint_pi(void) {
    jac_blank(); send();
    jac_addtext_P(0,PSTR("Easy as π")); jac_weight(1); jac_gravity_P(JAC_CENTER); jac_size_P(JAC_LARGE); send(); line();
    info_text(PSTR("Integer spigot | Decimal places"));
    SCI(K_PI10,"10"); SCI(K_PI25,"25"); SCI(K_PI50,"50"); line();
    jac_addtext_P(PI_RESULT,PSTR("")); jac_weight(1); jac_gravity_P(JAC_CENTER); jac_fgcolor_P(PSTR("A6F5B2")); jac_bgcolor_P(PSTR("101B13")); send(); line();
    info_text(PSTR("Calculation time (µs)"));
    jac_addtext_P(PI_TIME,PSTR("—")); jac_weight(1); jac_gravity_P(JAC_CENTER); send(); line();
    info_text(PSTR("Workspace: up to 382 bytes"));
    SCI(K_BENCH,"Back to calculator"); line();
    pi_update();
}
static void run_pi(uint8_t digits) {
    uint16_t work[PI_WORK];
    uint32_t start=timer();
    pi_compute(digits,work,piResult);
    piElapsed=timer()-start;
}
static void paint(void) {
    if (infoPage) { paint_info(); return; }
    if (piPage) { paint_pi(); return; }
    jac_blank(); send();
    jac_addtext_P(0,PSTR(CALC_NAME " Scientific Calculator")); jac_weight(1); jac_gravity_P(JAC_CENTER); jac_size_P(JAC_LARGE); send(); line();
    jac_addtext_P(DISPLAY,PSTR("0")); jac_weight(1); jac_size_P(JAC_LARGE); jac_gravity_P(JAC_RIGHT); jac_fgcolor_P(PSTR("A6F5B2")); jac_bgcolor_P(PSTR("101B13")); jac_valign_P(PSTR("FILL")); send(); keyline();
    jac_addtext_P(0,PSTR("Calculation time (µs): ")); send();
    jac_addtext_P(TIMING,PSTR("—")); jac_weight(1); jac_gravity_P(JAC_RIGHT); send(); line();
    SCI(K_MODE,"DEG"); SCI(K_PI,"π"); button(K_CLEAR,PSTR("AC"),PSTR("9E3434")); OP(K_DEL,"DEL"); keyline();
    SCI(K_SIN,"sin"); SCI(K_COS,"cos"); SCI(K_TAN,"tan"); SCI(K_SQRT,"√x"); keyline();
    SCI(K_ASIN,"asin"); SCI(K_ACOS,"acos"); SCI(K_ATAN,"atan"); SCI(K_CBRT,"∛x"); keyline();
    SCI(K_LN,"ln"); SCI(K_LOG,"log"); SCI(K_EXP,"eˣ"); SCI(K_EXP10,"10ˣ"); keyline();
    SCI(K_SQUARE,"x²"); SCI(K_POWER,"xʸ"); SCI(K_RECIP,"1/x"); SCI(K_ABS,"|x|"); keyline();
    SCI(K_MC,"MC"); SCI(K_MR,"MR"); SCI(K_MPLUS,"M+"); SCI(K_MMINUS,"M−"); keyline();
    NUM(7,"7"); NUM(8,"8"); NUM(9,"9"); OP(K_DIV,"÷"); keyline();
    NUM(4,"4"); NUM(5,"5"); NUM(6,"6"); OP(K_MUL,"×"); keyline();
    NUM(1,"1"); NUM(2,"2"); NUM(3,"3"); OP(K_SUB,"−"); keyline();
    NUM(K_SIGN,"±"); NUM(0,"0"); NUM(K_DOT,"."); OP(K_ADD,"+"); keyline();
    SCI(K_EE,"EE"); button(K_EQ,PSTR("="),PSTR("28764A")); SCI(K_INFO,"Info"); SCI(K_BENCH,"Easy as π"); keyline();
    jac_addtext_P(0,PSTR("Native AVR | Software FP")); jac_weight(1); jac_gravity_P(JAC_CENTER); send(); line();
    char info[48], baud[12];
    clock_mhz(info);
    strcat_P(info,PSTR(" | UART "));
    ultoa(BAUD,baud,10); strcat(info,baud); strcat_P(info,PSTR(" baud"));
    info_value(info);
    update();
}
void jac_receive(uint8_t action,uint16_t id,uint8_t field,const char *value) {
    (void)value;
    if (field != JAC_END) return;
    if (action == JAC_CONNECT || action == JAC_DISCONNECT) {
        ready = paintPending = false; head = tail = 0;
        lastProbe = timer() - F_CPU/8UL;
    } else if (action == JAC_DATETIME && !ready) paintPending = true;
    else if (action == JAC_ACTION && ready && id >= KEY_BASE && id <= KEY_BASE+K_PI50) {
        uint8_t next=(head+1)&7;
        if (next != tail) { queue[head]=(uint8_t)(id-KEY_BASE); head=next; }
    }
}
int main(void) {
#ifdef CALC_STACK_CHECK
    stack_paint(); /* Before enabling interrupts, below the live main frame. */
#endif
    jac_uart_init();
    TCCR1A=0; TCCR1B=0; TCNT1=0; TIFR1=_BV(TOV1); TIMSK1=_BV(TOIE1); TCCR1B=_BV(CS11);
    sei(); lastProbe=timer()-F_CPU/8UL;
    for (;;) {
        jac_poll();
        if (paintPending) {
            paintPending=false; ready=true;
            jac_setmode_P(NULL); jac_title_P(PSTR(CALC_NAME)); send();
            paint();
        }
        uint32_t now=timer();
        if (!ready && now-lastProbe >= F_CPU/8UL) { lastProbe=now; jac_datetime(); jac_send(); }
        if (ready && head != tail) {
            uint8_t key=queue[tail]; tail=(tail+1)&7;
            if (piPage) {
                if (key==K_BENCH) { piPage=false; head=tail=0; paint(); }
                else if (key>=K_PI10 && key<=K_PI50) {
                    piSelected=key;
                    run_pi(key==K_PI10?10:key==K_PI25?25:50);
                    pi_update();
                }
                continue;
            }
            if (!infoPage && key==K_BENCH) { piPage=true; head=tail=0; paint(); continue; }
            if (key == K_INFO) { infoPage = !infoPage; head = tail = 0; paint(); continue; }
            if (infoPage || key>K_INFO) continue;
            uint32_t start=timer(); bool calculated=calc_key(&calc,key); uint32_t duration=timer()-start;
            if (calculated) { elapsed=duration; timed=true; }
            if (key==K_CLEAR) timed=false;
            update();
        }
    }
}
