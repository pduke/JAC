/* JAC - JSON Automation Console
 * File: main.c
 * Description: Bare-metal PIC scientific calculator UI and platform services.
 * Author: Paul Duke
 * Created: 2026-12-22
 * SPDX-License-Identifier: MIT
 */
#include "calculator.h"
#include "benchmark-pi.h"
#include "jac-client.h"
#include "platform.h"
#include <stdio.h>
#include <math.h>
#include <float.h>
#include <string.h>
#define CALC_NAME PLATFORM_NAME
#if defined(JAC_PIC24) && DBL_MANT_DIG > 24
#define CALC_FP "Software FP64"
#else
#define CALC_FP "Software FP32"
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
static void send(void) { jac_send(); jac_poll(); }
static void line(void) { jac_newline(); send(); }
static void keyline(void) { jac_newline(); jac_weight(1); send(); jac_addspace(); jac_height("2"); send(); }
static void button(uint8_t key, const char *label, const char *color) {
    jac_addbutton(KEY_BASE+key,label); jac_weight(1); jac_valign(JAC_FILL); jac_size(JAC_LARGE);
    jac_fgcolor("FFFFFF"); jac_bgcolor(color); send();
}
#define NUM(k,s) button(k,s,"354252")
#define OP(k,s) button(k,s,"805322")
#define SCI(k,s) button(k,s,"254F70")
static void format_time(uint32_t ticks, char buf[64]) {
    /* Integer formatting: no FP conversion in benchmark timing. */
    snprintf(buf,64,"%lu.000",(unsigned long)ticks);
}
static void update(void) {
    char buf[64];
    if (calc.error) jac_settext(DISPLAY,"Error");
    else if (calc.entering) jac_settext(DISPLAY,calc.entry);
    else {
        double a=fabs(calc.value);
        if (a==0) strcpy(buf,"0");
        else if (a>=0.0001 && a<1000000) {
            int places=DBL_DIG-1-(int)floor(log10(a));
            if (places<0) places=0;
            snprintf(buf,sizeof buf,"%.*f",places,calc.value);
            if (places) {
                char *end=buf+strlen(buf);
                while (end>buf && end[-1]=='0') *--end=0;
                if (end>buf && end[-1]=='.') *--end=0;
            }
        } else snprintf(buf,sizeof buf,"%.*e",DBL_DIG-1,calc.value);
        jac_settext(DISPLAY,buf);
    }
    send();
    if (timed) { format_time(elapsed,buf); jac_settext(TIMING,buf); }
    else jac_settext(TIMING,"\xe2\x80\x94");
    send();
    jac_setbutton(KEY_BASE+K_MODE,calc.radians?"RAD":"DEG"); send();
}
static void info_value(const char *s) {
    jac_addtext(0,s); jac_weight(1); jac_gravity(JAC_CENTER); send(); line();
}
static void paint_info(void) {
    jac_blank(); send();
    info_value(CALC_NAME " Hardware information");
    info_value(PLATFORM_MEMORY);
    info_value(PLATFORM_CPU_BITS " " PLATFORM_ARCH " | " CALC_FP);
    char buf[64];
    info_value("Configured CPU clock");
    snprintf(buf,sizeof buf,"%lu MHz",(unsigned long)(F_CPU/1000000UL)); info_value(buf);
    info_value("Double: bits / guaranteed decimal digits");
    snprintf(buf,sizeof buf,"%u / %d",(unsigned)(sizeof(double)*8),DBL_DIG); info_value(buf);
    info_value("Transport: external Bluetooth SPP / UART");
    snprintf(buf,sizeof buf,PLATFORM_UART " | %lu baud",(unsigned long)JAC_PIC_BAUD); info_value(buf);
    info_value(PLATFORM_TIMER);
    info_value("JAC 1.0 | PIC Calculator Update " PLATFORM_UPDATE);
    SCI(K_INFO,"Back to calculator"); line();
}
static void pi_update(void) {
    char buf[64];
    jac_settext(PI_RESULT,piResult); send();
    for (uint8_t k=K_PI10; k<=K_PI50; ++k) {
        jac_setstyle(KEY_BASE+k); jac_bgcolor(k==piSelected?"28764A":"254F70"); send();
    }
    if (*piResult) {
        format_time(piElapsed,buf);
        jac_settext(PI_TIME,buf); send();
    }
}
static void paint_pi(void) {
    jac_blank(); send();
    jac_addtext(0,"Easy as \xcf\x80"); jac_weight(1); jac_gravity(JAC_CENTER); jac_size(JAC_LARGE); send(); line();
    info_value("Integer spigot | Decimal places");
    SCI(K_PI10,"10"); SCI(K_PI25,"25"); SCI(K_PI50,"50"); line();
    jac_addtext(PI_RESULT,""); jac_weight(1); jac_gravity(JAC_CENTER); jac_fgcolor("A6F5B2"); jac_bgcolor("101B13"); send(); line();
    info_value("Calculation time (\xc2\xb5s)");
    jac_addtext(PI_TIME,"\xe2\x80\x94"); jac_weight(1); jac_gravity(JAC_CENTER); send(); line();
    info_value("Workspace: up to 382 bytes");
    SCI(K_BENCH,"Back to calculator"); line();
    pi_update();
}
static void run_pi(uint8_t digits) {
    /* XC8 compiled-stack objects must fit within a RAM bank.
     * Fixed storage permits the full 382-byte workspace. */
    static uint16_t work[PI_WORK];
    uint32_t start=platform_ticks();
    pi_compute(digits,work,piResult);
    piElapsed=platform_ticks()-start;
}
static void paint(void) {
    if (infoPage) { paint_info(); return; }
    if (piPage) { paint_pi(); return; }
    jac_blank(); send();
    jac_addtext(0,CALC_NAME " Scientific Calculator"); jac_weight(1); jac_gravity(JAC_CENTER); jac_size(JAC_LARGE); send(); line();
    jac_addtext(DISPLAY,"0"); jac_weight(1); jac_size(JAC_LARGE); jac_gravity(JAC_RIGHT); jac_fgcolor("A6F5B2"); jac_bgcolor("101B13"); jac_valign(JAC_FILL); send(); keyline();
    jac_addtext(0,"Calculation time (\xc2\xb5s): "); send();
    jac_addtext(TIMING,"\xe2\x80\x94"); jac_weight(1); jac_gravity(JAC_RIGHT); send(); line();
    SCI(K_MODE,"DEG"); SCI(K_PI,"\xcf\x80"); button(K_CLEAR,"AC","9E3434"); OP(K_DEL,"DEL"); keyline();
    SCI(K_SIN,"sin"); SCI(K_COS,"cos"); SCI(K_TAN,"tan"); SCI(K_SQRT,"\xe2\x88\x9ax"); keyline();
    SCI(K_ASIN,"asin"); SCI(K_ACOS,"acos"); SCI(K_ATAN,"atan"); SCI(K_CBRT,"\xe2\x88\x9bx"); keyline();
    SCI(K_LN,"ln"); SCI(K_LOG,"log"); SCI(K_EXP,"e\xcb\xa3"); SCI(K_EXP10,"10\xcb\xa3"); keyline();
    SCI(K_SQUARE,"x\xc2\xb2"); SCI(K_POWER,"x\xca\xb8"); SCI(K_RECIP,"1/x"); SCI(K_ABS,"|x|"); keyline();
    SCI(K_MC,"MC"); SCI(K_MR,"MR"); SCI(K_MPLUS,"M+"); SCI(K_MMINUS,"M\xe2\x88\x92"); keyline();
    NUM(7,"7"); NUM(8,"8"); NUM(9,"9"); OP(K_DIV,"\xc3\xb7"); keyline();
    NUM(4,"4"); NUM(5,"5"); NUM(6,"6"); OP(K_MUL,"\xc3\x97"); keyline();
    NUM(1,"1"); NUM(2,"2"); NUM(3,"3"); OP(K_SUB,"\xe2\x88\x92"); keyline();
    NUM(K_SIGN,"\xc2\xb1"); NUM(0,"0"); NUM(K_DOT,"."); OP(K_ADD,"+"); keyline();
    SCI(K_EE,"EE"); button(K_EQ,"=","28764A"); SCI(K_INFO,"Info"); SCI(K_BENCH,"Easy as \xcf\x80"); keyline();
    info_value("Native " PLATFORM_ARCH " | " CALC_FP);
    char info[64];
    snprintf(info,sizeof info,"%lu MHz | UART %lu baud",(unsigned long)(F_CPU/1000000UL),(unsigned long)JAC_PIC_BAUD);
    info_value(info);
    update();
}
void jac_receive(uint8_t action,uint16_t id,uint8_t field,const char *value) {
    (void)value;
    if (field != JAC_END) return;
    if (action == JAC_CONNECT || action == JAC_DISCONNECT) {
        ready = paintPending = false; head = tail = 0;
        lastProbe = platform_ticks() - PLATFORM_TICK_HZ;
    } else if (action == JAC_DATETIME && !ready) paintPending = true;
    else if (action == JAC_ACTION && ready && id >= KEY_BASE && id <= KEY_BASE+K_PI50) {
        uint8_t next=(head+1)&7;
        if (next != tail) { queue[head]=(uint8_t)(id-KEY_BASE); head=next; }
    }
}
void calculator_setup(void) {
    platform_init();
    lastProbe=platform_ticks()-PLATFORM_TICK_HZ;
}
void calculator_loop(void) {
        jac_poll();
        if (paintPending) {
            paintPending=false; ready=true;
            jac_settitle(CALC_NAME); send();
            paint();
        }
        uint32_t now=platform_ticks();
        if (!ready && now-lastProbe >= PLATFORM_TICK_HZ) { lastProbe=now; jac_datetime(); jac_send(); }
        if (ready && head != tail) {
            uint8_t key=queue[tail]; tail=(tail+1)&7;
            if (piPage) {
                if (key==K_BENCH) { piPage=false; head=tail=0; paint(); }
                else if (key>=K_PI10 && key<=K_PI50) {
                    piSelected=key;
                    run_pi(key==K_PI10?10:key==K_PI25?25:50);
                    pi_update();
                }
                return;
            }
            if (!infoPage && key==K_BENCH) { piPage=true; head=tail=0; paint(); return; }
            if (key == K_INFO) { infoPage = !infoPage; head = tail = 0; paint(); return; }
            if (infoPage || key>K_INFO) return;
            uint32_t start=platform_ticks(); bool calculated=calc_key(&calc,key); uint32_t duration=platform_ticks()-start;
            if (calculated) { elapsed=duration; timed=true; }
            if (key==K_CLEAR) timed=false;
            update();
        }
}
#ifndef JAC_HOST_TEST
void main(void) {
    calculator_setup();
    for (;;) calculator_loop();
}
#endif
