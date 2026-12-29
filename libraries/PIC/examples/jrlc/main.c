/* JAC - Paul Duke - MIT. jrlc-08: calibrated single-result RC resistance meter. */
#include "platform.h"
#include "jac-client.h"
#include <stdbool.h>

enum { STATUS=1, RESULT=2, BIN=3, MEASURE=110, AUTO=111 };
enum { IDLE, PRECHARGE, DISCHARGE, CHARGE, RESET, REPORT };
static uint8_t state, count;
static bool ready,paint_pending,request,auto_mode,toggle_pending;
static uint32_t last_probe,started,last_adc,last_capture,last_completed;
static uint16_t zero;
static uint32_t discharge_us,pre_drain_us,pre_us;
#define AUTO_GAP_US 250000UL
#define PRECHARGE_TIMEOUT_US 5000000UL
#define ADC_INTERVAL_US 100UL
#define DISCHARGE_TIMEOUT_US 5000000UL
static void send(void) { jac_send(); jac_poll(); }
static void line(void) { jac_newline(); send(); }
static void centered(const char *s)
{
    jac_addtext(0,s); jac_weight(1); jac_gravity(JAC_CENTER); send(); line();
}
static void field(uint16_t id)
{
    jac_addtext(id,"--"); jac_weight(1); jac_gravity(JAC_CENTER);
    if (id==RESULT || id==BIN) jac_size(JAC_LARGE);
    send(); line();
}
static char *append(char *p,const char *s)
{
    while (*s) *p++=*s++;
    *p=0; return p;
}
static char *number(char *p,uint32_t n)
{
    char rev[10]; uint8_t i=0;
    do { uint32_t q=n/10u; rev[i++]=(char)('0'+n-q*10u); n=q; } while(n);
    while(i) *p++=rev[--i];
    *p=0; return p;
}
static char *micros(char *p,uint32_t ticks)
{
    p=number(p,ticks/8u);
    uint16_t frac=(uint16_t)(ticks%8u)*125u;
    *p++='.'; *p++=(char)('0'+frac/100u);
    *p++=(char)('0'+(frac/10u)%10u); *p++=(char)('0'+frac%10u); *p=0;
    return p;
}
/* Provisional bench calibration: short 826.75 ticks, 97.8 kOhm at
   79872.25 ticks. K = 1.23726208 ohms/tick, rounded to 1.2373.
   Preserve fractional offset using quarter ticks and split products. */
uint32_t jrlc_ohms(uint32_t ticks)
{
    uint32_t raw4=ticks*4UL;
    if (raw4<=3307UL) return 0;
    uint32_t delta=raw4-3307UL, q=delta/40000UL, r=delta%40000UL;
    return q*12373UL+(r*12373UL+20000UL)/40000UL;
}
/* E24 preferred values, including first value of next decade.
   Select closest absolute resistance, lower value on a tie.
   Below 100 ohms our present short uncertainty makes bins unreliable. */
uint32_t jrlc_bin_ohms(uint32_t ohms)
{
    static const uint8_t e24[]={10,11,12,13,15,16,18,20,22,24,27,30,33,
                               36,39,43,47,51,56,62,68,75,82,91,100};
    if (ohms<100UL || ohms>21000000UL) return 0;
    uint32_t scale=1, best=0, error=UINT32_MAX;
    while (ohms/scale>=100UL) scale*=10UL;
    for (uint8_t i=0;i<sizeof(e24);i++) {
        uint32_t v=(uint32_t)e24[i]*scale;
        uint32_t d=v>=ohms?v-ohms:ohms-v;
        if (d<error) { error=d; best=v; }
    }
    return best;
}
static void bin_text(char *buf,uint32_t ohms)
{
    uint32_t bin=jrlc_bin_ohms(ohms);
    if (!bin) { append(buf,"-- (low range)"); return; }
    uint32_t div=bin>=1000000UL?1000000UL:(bin>=1000UL?1000UL:1UL);
    char *p=number(buf,bin/div);
    uint32_t rem=bin%div;
    if (rem) {
        *p++='.';
        *p++=(char)('0'+rem/(div/10UL));
    }
    append(p,div==1000000UL?" MOhm":(div==1000UL?" kOhm":" ohms"));
}
static void set(uint16_t id,const char *s)
{
    if (ready) { jac_settext(id,s); send(); }
}
static void logtext(const char *s)
{
    if (ready) { jac_logwrite(s); send(); }
}
static void paint(void)
{
    jac_blank(); send();
    centered("jrlc - Resistance meter");
    jac_addbutton(MEASURE,"Measure"); jac_weight(1); jac_size(JAC_LARGE); send();
    jac_addbutton(AUTO,"Start Auto"); jac_weight(1); jac_size(JAC_LARGE); send(); line();
    centered("Resistance (ohms)");
    field(RESULT);
    centered("Nearest E24 bin");
    field(BIN);
    field(STATUS);
    set(STATUS,"Ready - insert a resistor");
}
void jac_receive(uint8_t action,uint16_t id,uint8_t field_id,const char *value)
{
    (void)value;
    if (field_id!=JAC_END) return;
    if (action==JAC_CONNECT || action==JAC_DISCONNECT) {
        rc_stop(); state=IDLE; request=false; ready=paint_pending=false;
        auto_mode=toggle_pending=false;
        last_probe=platform_ticks()-PLATFORM_TICK_HZ;
    } else if (action==JAC_DATETIME && !ready) paint_pending=true;
    else if (action==JAC_ACTION && ready) {
        if (id==AUTO) toggle_pending=!toggle_pending;
        else if (id==MEASURE && state==IDLE && !auto_mode) request=true;
    }
}
void jrlc_setup(void)
{
    platform_init(); rc_stop(); last_probe=platform_ticks()-PLATFORM_TICK_HZ;
}
static void condition(void)
{
    if (!ready) return;
    rc_stop(); state=REPORT;
    if (auto_mode) set(STATUS,count==0u?"Auto - warm-up (last result)":"Auto - measuring (last result)");
    else set(STATUS,count==0u?"Warming up...":"Measuring...");
    if (!ready) return;
    rc_precharge(); state=PRECHARGE;
    started=last_adc=platform_ticks();
}
static void begin(void)
{
    request=false; state=REPORT; rc_stop();
    count=0; zero=0; discharge_us=0; pre_us=0; pre_drain_us=0;
    if (!auto_mode) { set(RESULT,"--"); set(BIN,"--"); }
    logtext("\njrlc-08: 1 warm-up discarded, 2 actual; bench calibrated\n");
    logtext("No, Cal ohms, SMT ticks, charge us, ADC, drain us, pre us, pre drain us\n");
    condition();
}
static void captured(void)
{
    char buf[72]; char *p;
    state=REPORT;
    uint32_t r=jrlc_ohms(last_capture);
    ++count;
    p=number(buf,count); p=append(p,", "); p=number(p,r);
    p=append(p,", "); p=number(p,last_capture);
    p=append(p,", "); p=micros(p,last_capture);
    p=append(p,", "); p=number(p,zero);
    p=append(p,", "); p=number(p,discharge_us);
    p=append(p,", "); p=number(p,pre_us);
    p=append(p,", "); p=number(p,pre_drain_us);
    append(p,"\n"); logtext(buf);
    if (!ready) return;
    if (count==2u) {
        number(buf,r); set(RESULT,buf);
        bin_text(buf,r); set(BIN,buf);
        set(STATUS,auto_mode?"Auto - result":"Complete");
        last_completed=platform_ticks(); state=IDLE;
    } else condition();
}
static void failed(const char *msg,bool open)
{
    char buf[72]; char *p=number(buf,count+1u);
    rc_stop(); state=REPORT;
    p=append(p,", ERROR: "); p=append(p,msg);
    p=append(p,", ADC: "); p=number(p,zero);
    append(p,"\n"); logtext(buf);
    set(RESULT,"--"); set(BIN,"--");
    if (auto_mode && !open) {
        auto_mode=false;
        if (ready) { jac_setbutton(AUTO,"Start Auto"); send(); }
    }
    set(STATUS,auto_mode?"Auto - open / out of range":msg);
    last_completed=platform_ticks(); state=IDLE;
}
static void toggle_auto(void)
{
    toggle_pending=false;
    auto_mode=!auto_mode;
    request=false;
    if (!auto_mode) {
        /* Abort safely even if a capture or conditioning is in progress. */
        rc_stop(); state=IDLE;
        if (ready) { jac_setbutton(AUTO,"Start Auto"); send(); }
        set(STATUS,"Auto stopped");
        return;
    }
    if (ready) { jac_setbutton(AUTO,"Stop Auto"); send(); }
    if (!ready) return;
    if (state==IDLE) {
        set(RESULT,"--"); set(BIN,"--");
        if (ready) begin();
    }
}
void jrlc_loop(void)
{
    jac_poll();
    if (paint_pending) {
        paint_pending=false; ready=true; state=REPORT;
        jac_settitle("jrlc - PIC16"); send(); paint(); state=IDLE;
    }
    uint32_t now=platform_ticks();
    if (!ready) {
        if (now-last_probe>=PLATFORM_TICK_HZ) { last_probe=now; jac_datetime(); jac_send(); }
        return;
    }
    if (toggle_pending) { toggle_auto(); return; }
    if (state==IDLE && (request || (auto_mode && now-last_completed>=AUTO_GAP_US))) {
        begin(); return;
    }
    if (state==PRECHARGE && now-last_adc>=ADC_INTERVAL_US) {
        last_adc=now;
        int a=rc_adc();
        if (a<0) { failed("Precharge ADC timeout",false); return; }
        zero=(uint16_t)a;
        if (zero==4095u) {
            uint32_t t=platform_ticks();
            pre_us=t-started;
            started=t;
            rc_stop(); state=DISCHARGE; last_adc=started;
        } else if (platform_ticks()-started>=PRECHARGE_TIMEOUT_US)
            failed("Precharge not full - ADC 4095 required",false);
    } else if ((state==DISCHARGE || state==RESET) && now-last_adc>=ADC_INTERVAL_US) {
        last_adc=now;
        int a=rc_adc();
        if (a<0) { failed("ADC timeout",false); return; }
        zero=(uint16_t)a;
        if (zero==0u) {
            if (state==RESET) {
                /* Measure post-capture drain before any report/UART delay. */
                discharge_us=platform_ticks()-started;
                captured();
            } else {
                pre_drain_us=platform_ticks()-started;
                rc_start(); started=platform_ticks(); state=CHARGE;
                /* No JAC output between excitation and hardware capture. */
            }
        } else if (platform_ticks()-started>=DISCHARGE_TIMEOUT_US)
            failed("Not discharged - check circuit",false);
    } else if (state==CHARGE) {
        int r=rc_capture(&last_capture);
        if (r>0) {
            started=platform_ticks();
            rc_stop(); state=RESET; last_adc=started;
        } else if (r<0 || now-started>=2000000u) failed("Charge timeout - open or out of range",true);
    }
}
#ifndef JAC_HOST_TEST
void main(void) { jrlc_setup(); for (;;) jrlc_loop(); }
#endif
