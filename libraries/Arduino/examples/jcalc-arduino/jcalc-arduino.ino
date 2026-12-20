/* JAC - JSON Automation Console
 * File: jcalc-arduino.ino
 * Description: Arduino scientific calculator using the JACClient library.
 * Author: Paul Duke
 * Created: 2026-12-15
 * SPDX-License-Identifier: MIT
 */
#include <JACClient.h>
extern "C" {
#include "calculator.h"
}
#include "benchmark-pi.h"
#include <stdlib.h>
#include <math.h>
#include <float.h>
#include <string.h>
#include <stdio.h>

#if defined(ARDUINO_AVR_NANO)
#define CALC_NAME "Arduino Nano"
#elif defined(ARDUINO_AVR_UNO)
#define CALC_NAME "Arduino Uno"
#elif defined(ARDUINO_RASPBERRY_PI_PICO_2W)
#define CALC_NAME "Pico 2 W"
#define CALC_PICO2W 1
#elif defined(ARDUINO_ESP32_DEV) || (defined(ARDUINO_ARCH_ESP32) && defined(CONFIG_IDF_TARGET_ESP32))
#define CALC_NAME "ESP32"
#define CALC_ESP32 1
#else
#define CALC_NAME "Arduino"
#endif
// Application serial rate, independent of the Arduino bootloader upload rate.
#ifndef CALC_BAUD
#if defined(CALC_ESP32)
#define CALC_BAUD 921600UL
#else
#define CALC_BAUD 115200UL
#endif
#endif
#if defined(CALC_PICO2W) || defined(CALC_ESP32)
#define CALC_DISPLAY_DIGITS DBL_DIG
#else
#define CALC_DISPLAY_DIGITS 7
#endif

#ifdef __AVR__
#include <avr/io.h>
#include <avr/pgmspace.h>
#define CALC_SNPRINTF(buf, len, fmt, ...) snprintf_P(buf, len, PSTR(fmt), __VA_ARGS__)
#include <util/atomic.h>
// Stack high-water mark: this example does not allocate heap memory.
extern "C" { extern char __heap_start; extern char *__brkval; }
static bool stackPainted;
static inline __attribute__((always_inline)) void stack_paint(void) {
    ATOMIC_BLOCK(ATOMIC_RESTORESTATE) {
        if (!__brkval) {
            uintptr_t top = SP;
            for (uintptr_t p=(uintptr_t)&__heap_start; p+32u<top; ++p)
                *(volatile uint8_t *)p=(uint8_t)(p ^ 0xA5u);
            stackPainted=true;
        }
    }
}
static uint16_t stack_gap(void) {
    uintptr_t p=(uintptr_t)&__heap_start, start=p, top=SP;
    if (!stackPainted || __brkval) return 0;
    while (p+32u<top && *(volatile uint8_t *)p==(uint8_t)(p ^ 0xA5u)) ++p;
    return (uint16_t)(p-start);
}
#else
#define CALC_SNPRINTF(buf, len, fmt, ...) snprintf(buf, len, fmt, __VA_ARGS__)
#endif
#define CALC_DISPLAY_ID 1
#define TIMING 2
#define KEY_BASE 100
#define PI_RESULT 3
#define PI_TIME 4
enum { K_BENCH=K_INFO+1, K_PI10, K_PI25, K_PI50 };
static Calculator calc;
static bool ready, paintPending, infoPage;
#if defined(CALC_PICO2W)
static bool usbAttached;
#endif
static uint8_t queue[8], head, tail;
static bool timed, piPage;
static uint8_t piSelected;
static char piResult[PI_MAX+3];
static uint32_t piElapsed;
static uint32_t lastProbe, elapsed;
// Use Arduino's normal timebase; no timer registers or ISRs are reserved.
static uint32_t timer(void) { return (uint32_t)micros(); }
static void format_fixed(double value, unsigned char places, char *buf) {
#ifdef __AVR__
    dtostrf(value,0,places,buf);
#else
    CALC_SNPRINTF(buf,24,"%.*f",(int)places,value);
#endif
}
static void format_scientific(double value, char *buf) {
#ifdef __AVR__
    dtostre(value,buf,6,0);
#else
    CALC_SNPRINTF(buf,24,"%.*e",CALC_DISPLAY_DIGITS-1,value);
#endif
}
static void format_time(uint32_t us, char *buf) {
    CALC_SNPRINTF(buf,24,"%lu",(unsigned long)us);
}
static void send(void) { jac_send(); jac_poll(); }
static void line(void) { jac_newline(); send(); }
static void keyline(void) { jac_newline(); jac_weight(1); send(); jac_addspace(); jac_height(F("2")); send(); }
static void button(uint8_t key, const __FlashStringHelper *label, const __FlashStringHelper *color) {
    jac_addbutton(KEY_BASE+key,label); jac_weight(1); jac_valign(JAC_FILL); jac_size(JAC_LARGE);
    jac_fgcolor(F("FFFFFF")); jac_bgcolor(color); send();
}
#define NUM(k,s) button(k,F(s),F("354252"))
#define OP(k,s) button(k,F(s),F("805322"))
#define SCI(k,s) button(k,F(s),F("254F70"))
static void update(void) {
    char buf[24];
    if (calc.error) jac_settext(CALC_DISPLAY_ID,F("Error"));
    else if (calc.entering) jac_settext(CALC_DISPLAY_ID,calc.entry);
    else {
        double a = fabs(calc.value);
        if (a == 0) jac_settext(CALC_DISPLAY_ID,F("0"));
        else {
            if (a >= 0.0001 && a < 1000000) {
                int places = CALC_DISPLAY_DIGITS-1-(int)floor(log10(a));
                format_fixed(calc.value,(unsigned char)places,buf);
                char *p = buf; while (*p) ++p;
                if (places) { while (p > buf && p[-1]=='0') *--p=0; if (p>buf && p[-1]=='.') *--p=0; }
            } else format_scientific(calc.value,buf);
            jac_settext(CALC_DISPLAY_ID,buf);
        }
    }
    send();
    if (timed) { format_time(elapsed,buf); jac_settext(TIMING,buf); }
    else jac_settext(TIMING,F("—"));
    send();
    jac_setbutton(KEY_BASE+K_MODE,calc.radians?F("RAD"):F("DEG")); send();
}
static void info_text(const __FlashStringHelper *s) {
    jac_addtext(0,s); jac_weight(1); jac_gravity(JAC_CENTER); send(); line();
}
static void info_value(const char *s) {
    jac_addtext(0,s); jac_weight(1); jac_gravity(JAC_CENTER); send(); line();
}
static void clock_mhz(char *buf) {
    CALC_SNPRINTF(buf,24,"%lu MHz",(unsigned long)(F_CPU/1000000UL));
}
static void paint_info(void) {
    jac_blank(); send();
    info_text(F(CALC_NAME " Hardware information"));
#if defined(CALC_PICO2W)
    info_text(F("RP2350 | Flash 4 MiB | SRAM 520 KiB"));
    info_text(F("32-bit Cortex-M33 | Hardware FP"));
#elif defined(CALC_ESP32)
    info_text(F("ESP32 | Xtensa LX6 | SRAM 520 KiB"));
    info_text(F("Hardware FP32 | Software FP64"));
#else
    info_text(F("ATmega328P | Flash 32 KiB | SRAM 2 KiB"));
    info_text(F("8-bit AVR | Software floating point"));
#endif
    char buf[24];
    info_text(F("Configured CPU clock"));
    clock_mhz(buf); info_value(buf);
    info_text(F("Double: bits / guaranteed decimal digits"));
    CALC_SNPRINTF(buf,sizeof buf,"%u / %u",(unsigned)(sizeof(double)*8),(unsigned)DBL_DIG); info_value(buf);
#if defined(CALC_PICO2W)
    info_text(F("Transport"));
    info_text(F("Native USB CDC serial"));
    info_text(F("Arduino micros() | 1 us units"));
    info_text(F("JAC 1.0 | Arduino Calculator"));
#elif defined(CALC_ESP32)
    info_text(F("Transport: USB-UART"));
    info_text(F("UART baud"));
    CALC_SNPRINTF(buf,sizeof buf,"%lu",(unsigned long)CALC_BAUD); info_value(buf);
    info_text(F("Arduino micros() | 1 us units"));
    info_text(F("JAC 1.0 | Arduino Calculator"));
#else
    info_text(F("UART baud"));
    CALC_SNPRINTF(buf,sizeof buf,"%lu",(unsigned long)CALC_BAUD); info_value(buf);
    info_text(F("Arduino micros() | 16 MHz AVR: 4 us"));
    info_text(F("JAC 1.0 | Arduino Calculator Update 02"));
#endif
#ifdef __AVR__
    info_text(F("Unused SRAM (bytes, stack watermark)"));
    if (stackPainted && !__brkval) {
        CALC_SNPRINTF(buf,sizeof buf,"%u",(unsigned)stack_gap()); info_value(buf);
    } else info_text(F("Unavailable"));
#endif
    SCI(K_INFO,"Back to calculator"); line();
}
static void pi_update(void) {
    char buf[24];
    jac_settext(PI_RESULT,piResult); send();
    for (uint8_t k=K_PI10; k<=K_PI50; ++k) {
        jac_setstyle(KEY_BASE+k); jac_bgcolor(k==piSelected?F("28764A"):F("254F70")); send();
    }
    if (*piResult) {
        format_time(piElapsed,buf);
        jac_settext(PI_TIME,buf); send();
    }
}
static void paint_pi(void) {
    jac_blank(); send();
    jac_addtext(0,F("Easy as π")); jac_weight(1); jac_gravity(JAC_CENTER); jac_size(JAC_LARGE); send(); line();
    info_text(F("Integer spigot | Decimal places"));
    SCI(K_PI10,"10"); SCI(K_PI25,"25"); SCI(K_PI50,"50"); line();
    jac_addtext(PI_RESULT,F("")); jac_weight(1); jac_gravity(JAC_CENTER); jac_fgcolor(F("A6F5B2")); jac_bgcolor(F("101B13")); send(); line();
    info_text(F("Calculation time (µs)"));
    jac_addtext(PI_TIME,F("—")); jac_weight(1); jac_gravity(JAC_CENTER); send(); line();
    info_text(F("Workspace: up to 382 bytes"));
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
    jac_addtext(0,F(CALC_NAME " Scientific Calculator")); jac_weight(1); jac_gravity(JAC_CENTER); jac_size(JAC_LARGE); send(); line();
    jac_addtext(CALC_DISPLAY_ID,F("0")); jac_weight(1); jac_size(JAC_LARGE); jac_gravity(JAC_RIGHT); jac_fgcolor(F("A6F5B2")); jac_bgcolor(F("101B13")); jac_valign(JAC_FILL); send(); keyline();
    jac_addtext(0,F("Calculation time (µs): ")); send();
    jac_addtext(TIMING,F("—")); jac_weight(1); jac_gravity(JAC_RIGHT); send(); line();
    SCI(K_MODE,"DEG"); SCI(K_PI,"π"); button(K_CLEAR,F("AC"),F("9E3434")); OP(K_DEL,"DEL"); keyline();
    SCI(K_SIN,"sin"); SCI(K_COS,"cos"); SCI(K_TAN,"tan"); SCI(K_SQRT,"√x"); keyline();
    SCI(K_ASIN,"asin"); SCI(K_ACOS,"acos"); SCI(K_ATAN,"atan"); SCI(K_CBRT,"∛x"); keyline();
    SCI(K_LN,"ln"); SCI(K_LOG,"log"); SCI(K_EXP,"eˣ"); SCI(K_EXP10,"10ˣ"); keyline();
    SCI(K_SQUARE,"x²"); SCI(K_POWER,"xʸ"); SCI(K_RECIP,"1/x"); SCI(K_ABS,"|x|"); keyline();
    SCI(K_MC,"MC"); SCI(K_MR,"MR"); SCI(K_MPLUS,"M+"); SCI(K_MMINUS,"M−"); keyline();
    NUM(7,"7"); NUM(8,"8"); NUM(9,"9"); OP(K_DIV,"÷"); keyline();
    NUM(4,"4"); NUM(5,"5"); NUM(6,"6"); OP(K_MUL,"×"); keyline();
    NUM(1,"1"); NUM(2,"2"); NUM(3,"3"); OP(K_SUB,"−"); keyline();
    NUM(K_SIGN,"±"); NUM(0,"0"); NUM(K_DOT,"."); OP(K_ADD,"+"); keyline();
    SCI(K_EE,"EE"); button(K_EQ,F("="),F("28764A")); SCI(K_INFO,"Info"); SCI(K_BENCH,"Easy as π"); keyline();
#if defined(CALC_PICO2W)
    jac_addtext(0,F(CALC_NAME " | Hardware FP")); jac_weight(1); jac_gravity(JAC_CENTER); send(); line();
    char info[48];
    CALC_SNPRINTF(info,sizeof info,"%lu MHz | USB CDC",(unsigned long)(F_CPU/1000000UL));
#elif defined(CALC_ESP32)
    jac_addtext(0,F(CALC_NAME " | Hardware FP32 | Software FP64")); jac_weight(1); jac_gravity(JAC_CENTER); send(); line();
    char info[48];
    CALC_SNPRINTF(info,sizeof info,"%lu MHz | UART %lu baud",(unsigned long)(F_CPU/1000000UL),(unsigned long)CALC_BAUD);
#else
    jac_addtext(0,F(CALC_NAME " | Software FP")); jac_weight(1); jac_gravity(JAC_CENTER); send(); line();
    char info[48];
    CALC_SNPRINTF(info,sizeof info,"%lu MHz | UART %lu baud",(unsigned long)(F_CPU/1000000UL),(unsigned long)CALC_BAUD);
#endif
    info_value(info);
    update();
}
void jac_receive(uint8_t action,uint16_t id,uint8_t field,const char *value) {
    (void)value;
    if (field != JAC_END) return;
    if (action == JAC_CONNECT || action == JAC_DISCONNECT) {
#if defined(CALC_PICO2W)
        // A new protocol session can recover a failed transmit after USB loss.
        jac_reset_tx();
#endif
        ready = paintPending = false; head = tail = 0;
        lastProbe = timer() - 1000000UL;
    } else if (action == JAC_DATETIME && !ready) paintPending = true;
    else if (action == JAC_ACTION && ready && id >= KEY_BASE && id <= KEY_BASE+K_PI50) {
        uint8_t next=(head+1)&7;
        if (next != tail) { queue[head]=(uint8_t)(id-KEY_BASE); head=next; }
    }
}
void setup() {
#ifdef __AVR__
    stack_paint();
#endif
    Serial.begin(CALC_BAUD);
    jac_begin(Serial);
    lastProbe=timer()-1000000UL;
}
void loop() {
#if defined(CALC_PICO2W)
    // USB CDC writes can fail before the host asserts DTR. Do not start a
    // protocol message until the host is ready; reset the streaming state
    // on every new USB session, not just on power-up.
    if (!Serial.dtr()) {
        usbAttached=false;
        ready=paintPending=false;
        head=tail=0;
        return;
    }
    if (!usbAttached) {
        usbAttached=true;
        jac_begin(Serial);
        ready=paintPending=false;
        head=tail=0;
        lastProbe=timer()-1000000UL;
    }
#endif
    jac_poll();
    if (paintPending) {
        paintPending=false; ready=true;
        jac_settitle(F(CALC_NAME)); send();
        paint();
    }
    uint32_t now=timer();
    if (!ready && now-lastProbe >= 1000000UL) { lastProbe=now; jac_datetime(); jac_send(); }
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
        uint32_t start=timer(); bool calculated=calc_key(&calc,key); uint32_t duration=timer()-start;
        if (calculated) { elapsed=duration; timed=true; }
        if (key==K_CLEAR) timed=false;
        update();
    }
}
