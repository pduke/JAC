/* JAC - Paul Duke - MIT. jrlc-22: resistance-only bench validation.
 * Measurement topology inspired by the AVR TransistorTester of Markus
 * Frejek and Karl-Heinz Kübbeler; this implementation is independently written.
 */
#include "platform.h"
#include "jac-client.h"
#include <stdbool.h>
enum { STATUS=1, RESULT=2, BIN=3, MEASURE=110, AUTO=111, ADC_TEST=112, TRACE=113 };
static bool ready, paint_pending, request, reference_request, trace_request;
static bool auto_mode, toggle_pending;
static uint32_t last_probe, last_completed;
#define AUTO_GAP_US 500000UL
enum { ST_READY, ST_MEASURE, ST_COMPLETE, ST_CONTINUOUS, ST_OPEN,
       ST_AUTO_OPEN, ST_DRAIN, ST_ADC, ST_INVALID, ST_STOPPED, ST_REF, ST_REF_OK, ST_REF_ERR };
static uint8_t last_status;

static char buf[96];
static ProbeTrace trace;
static void send(void) { jac_send(); }
static void line(void) { jac_newline(); send(); }
static void centered(uint16_t id,const char *s)
{
    jac_addtext(id,s); jac_weight(1); jac_gravity(JAC_CENTER);
    if(id==RESULT || id==BIN) jac_size(JAC_LARGE);
    send(); line();
}
static void set(uint16_t id,const char *s) { jac_settext(id,s); send(); }
static void status(uint8_t code)
{
    if(last_status==code) return;
    last_status=code;
    switch(code) {
    case ST_MEASURE: set(STATUS,"Measuring..."); break;
    case ST_COMPLETE: set(STATUS,"Complete"); break;
    case ST_CONTINUOUS: set(STATUS,"Continuous measurement"); break;
    case ST_OPEN: set(STATUS,"Open / out of range"); break;
    case ST_AUTO_OPEN: set(STATUS,"Continuous - open / out of range"); break;
    case ST_DRAIN: set(STATUS,"Not discharged"); break;
    case ST_ADC: set(STATUS,"ADC error"); break;
    case ST_INVALID: set(STATUS,"Invalid ADC readings"); break;
    case ST_STOPPED: set(STATUS,"Continuous stopped"); break;
    case ST_REF: set(STATUS,"ADC reference test..."); break;
    case ST_REF_OK: set(STATUS,"Reference test complete - see log"); break;
    case ST_REF_ERR: set(STATUS,"ADC reference error"); break;
    default: set(STATUS,"Ready - resistor only"); break;
    }
}
static char *append(char *p,const char *s) { while(*s) *p++=*s++; *p=0; return p; }
static char *number(char *p,uint32_t n)
{
    char rev[10]; uint8_t i=0;
    do { uint32_t q=n/10u; rev[i++]=(char)('0'+n-q*10u); n=q; } while(n);
    while(i) *p++=rev[--i];
    *p=0; return p;
}
/* R = reference * (Vhigh - Vlow)/(Vsource - Vhigh).
 * ADC reference cancels. With 12-bit counts and <=468800 ohms
 * all products (including rounding) fit in uint32_t.
 * Small negative DUT drops are quantization noise, not negative resistance.
 * Require at least 16 counts across the reference for a valid reading. */
int jrlc_resistance(const Probe *p,uint8_t range,uint8_t reverse,uint32_t *ohms)
{
    if (range>1 || reverse>1 || p->source>4095 || p->high>4095 || p->low>4095)
        return -1;
    if (p->source<3000 || p->low>500 || p->low>p->high+4u) return -1;
    if (p->source<=p->high+15u) return 0;
    uint16_t den=p->source-p->high;
    uint16_t num=p->high>p->low?p->high-p->low:0;
    uint32_t ref=range?(reverse?468800UL:467900UL):673UL;
    *ohms=(ref*num+den/2u)/den;
    return 1;
}
/* Bench short measured 0.4 ohms on the 673-ohm range.
 * Subtract that offset before rounding, saturating at zero.
 * High range and raw ratio arithmetic are unchanged. */
#define LOW_ZERO_TENTHS 4UL
static uint16_t low_calibrate(const Probe *p,uint8_t range,int valid,uint32_t *ohms)
{
    if (valid!=1 || range) return 1000u;
    uint16_t den=p->source-p->high;
    uint16_t num=p->high>p->low?p->high-p->low:0;
    uint32_t scaled=6730UL*num, offset=LOW_ZERO_TENTHS*den;
    scaled=scaled>offset?scaled-offset:0;
    *ohms=(scaled+5UL*den)/(10UL*den);
    uint32_t tenth=(scaled+den/2u)/den;
    return tenth<1000UL?(uint16_t)tenth:1000u;
}
static char *format_ohms(char *b,uint32_t ohms,uint16_t tenth)
{
    if(tenth>=1000u) return number(b,ohms);
    b=number(b,tenth/10u); *b++='.'; *b++=(char)('0'+tenth%10u); *b=0;
    return b;
}
/* Nearest E24 value in tenths of an ohm. Do not claim a bin below
 * 1 ohm: roughly 0.18 ohm/count is already a material uncertainty. */
static uint32_t bin_tenths(uint32_t ohms,uint16_t tenth)
{
    static const uint8_t e24[]={10,11,12,13,15,16,18,20,22,24,27,30,33,36,39,43,47,51,56,62,68,75,82,91,100};
    if(ohms>50000000UL) return 0;
    uint32_t value=tenth<1000u?tenth:ohms*10UL;
    if(value<10UL) return 0;
    uint32_t scale=1,best=0,error=UINT32_MAX;
    while(value/scale>=100UL) scale*=10UL;
    for(uint8_t i=0;i<sizeof(e24);i++) {
        uint32_t v=(uint32_t)e24[i]*scale,d=v>value?v-value:value-v;
        if(d<error) { error=d; best=v; }
    }
    return best;
}
static void bin_text(uint32_t bin)
{
    if(!bin) { append(buf,"--"); return; }
    uint32_t div=bin>=10000000UL?10000000UL:(bin>=10000UL?10000UL:10UL);
    char *b=number(buf,bin/div);
    uint32_t rem=bin%div;
    if(rem) {
        *b++='.';
        while(rem) { div/=10UL; *b++=(char)('0'+rem/div); rem%=div; }
        *b=0;
    }
    append(b,bin>=10000000UL?" MOhm":(bin>=10000UL?" kOhm":" ohms"));
}
static void paint(void)
{
    jac_blank(); send();
    centered(0,"jrlc - Resistance meter");
    jac_addbutton(MEASURE,"Measure"); jac_weight(1); jac_size(JAC_LARGE); send();
    jac_addbutton(AUTO,"Start Continuous"); jac_weight(1); jac_size(JAC_LARGE); send(); line();
    centered(0,"Resistance (ohms)"); centered(RESULT,"--");
    centered(0,"Nearest E24 bin"); centered(BIN,"--");
    centered(STATUS,"Ready - resistor only"); last_status=ST_READY;
    jac_addbutton(TRACE,"Measure + ADC trace"); jac_weight(1); send(); line();
    jac_addbutton(ADC_TEST,"ADC reference test"); jac_weight(1); send(); line();
}
static void log_probe(uint8_t range,uint8_t reverse,const Probe *p,int valid,uint32_t ohms,uint16_t tenth)
{
    char *b=append(buf,range?"470k, ":"680, ");
    b=append(b,reverse?"reverse, ":"forward, ");
    b=number(b,p->source); b=append(b,", "); b=number(b,p->high);
    b=append(b,", "); b=number(b,p->low); b=append(b,", ");
    if(valid==1) b=format_ohms(b,ohms,tenth); else b=append(b,valid==0?"open/range":"invalid");
    append(b,"\n"); jac_logwrite(buf); send();
}
static void log_samples(const char *label,const uint16_t *samples)
{
    char *b=append(buf,label);
    for(uint8_t i=0;i<TRACE_COUNT;i++) {
        if(i) b=append(b,", ");
        b=number(b,samples[i]);
    }
    append(b,"\n"); jac_logwrite(buf); send();
}
static void log_trace(void)
{
    log_samples("Source: ",trace.source);
    log_samples("High:   ",trace.high);
    log_samples("Low:    ",trace.low);
}
static void references(void)
{
    status(ST_REF);
    set(RESULT,"--"); set(BIN,"--");
    if(probe_references(&trace)) { status(ST_REF_ERR); return; }
    jac_logwrite("\njrlc-22: internal ADC test, AVDD reference, Fosc/64, no averaging\n"); send();
    log_samples("FVR 1.024 V: ",trace.source);
    log_samples("FVR 2.048 V: ",trace.high);
    log_samples("AVSS: ",trace.low);
    status(ST_REF_OK);
}
static void failed(uint8_t code)
{
    if(!auto_mode || last_status!=code) {
        set(RESULT,"--"); set(BIN,"--");
    }
    status(code);
}
static void measure(bool detailed)
{
    Probe p;
    uint32_t ohms=0,other=0;
    uint8_t range=0;
    int f,r;
    uint16_t tenth;
    if(!auto_mode) {
        status(ST_MEASURE);
        jac_logwrite("\njrlc-22: first sample, no averaging; low range zero -0.4 ohm\nRange, direction, source ADC, high ADC, low ADC, cal ohms\n"); send();
    }
    for (;;) {
        int rc=probe_read(range,0,&p,&trace);
        if(rc) { failed(rc==-2?ST_DRAIN:ST_ADC); return; }
        f=jrlc_resistance(&p,range,0,&ohms);
        tenth=low_calibrate(&p,range,f,&ohms);
        if(!auto_mode) log_probe(range,0,&p,f,ohms,tenth);
        if(detailed) log_trace();
        if(!range && (f==0 || (f==1 && ohms>10000UL))) { range=1; continue; }
        break;
    }
    int rc=probe_read(range,1,&p,&trace);
    if(rc) { failed(rc==-2?ST_DRAIN:ST_ADC); return; }
    r=jrlc_resistance(&p,range,1,&other);
    uint16_t other_tenth=low_calibrate(&p,range,r,&other);
    if(!auto_mode) log_probe(range,1,&p,r,other,other_tenth);
    if(detailed) log_trace();
    if(f<0 || r<0) { failed(ST_INVALID); return; }
    if(!f || !r) { failed(auto_mode?ST_AUTO_OPEN:ST_OPEN); return; }
    format_ohms(buf,ohms,tenth); set(RESULT,buf);
    bin_text(bin_tenths(ohms,tenth)); set(BIN,buf);
    if(auto_mode) {
        char *b=append(buf,"jrlc-22: ");
        b=format_ohms(b,ohms,tenth); b=append(b," ohms, reverse ");
        b=format_ohms(b,other,other_tenth); append(b," ohms\n");
        jac_logwrite(buf); send();
    }
    status(auto_mode?ST_CONTINUOUS:ST_COMPLETE);
}
static void toggle_auto(void)
{
    toggle_pending=false;
    auto_mode=!auto_mode;
    request=trace_request=reference_request=false;
    if(auto_mode) {
        jac_setbutton(AUTO,"Stop Continuous"); send();
        status(ST_CONTINUOUS);
        last_completed=platform_ticks()-AUTO_GAP_US;
    } else {
        probe_idle();
        jac_setbutton(AUTO,"Start Continuous"); send();
        status(ST_STOPPED);
    }
}
void jac_receive(uint8_t action,uint16_t id,uint8_t field,const char *value)
{
    (void)value;
    if(field!=JAC_END) return;
    if(action==JAC_CONNECT || action==JAC_DISCONNECT) {
        probe_idle(); ready=paint_pending=request=reference_request=trace_request=auto_mode=toggle_pending=false;
        last_probe=platform_ticks()-PLATFORM_TICK_HZ;
    } else if(action==JAC_DATETIME && !ready) paint_pending=true;
    else if(action==JAC_ACTION && ready) {
        if(id==AUTO) toggle_pending=!toggle_pending;
        else if(!auto_mode) {
            if(id==MEASURE) request=true;
            else if(id==ADC_TEST) reference_request=true;
            else if(id==TRACE) trace_request=true;
        }
    }
}
void jrlc_setup(void)
{
    platform_init(); probe_idle(); last_probe=platform_ticks()-PLATFORM_TICK_HZ;
}
void jrlc_loop(void)
{
    jac_poll();
    if(paint_pending) { paint_pending=false; ready=true; paint(); }
    if(!ready) {
        uint32_t now=platform_ticks();
        if(now-last_probe>=PLATFORM_TICK_HZ) {
            last_probe=now; jac_datetime(); send();
        }
    } else {
        if(toggle_pending) toggle_auto();
        if(auto_mode) {
            if(platform_ticks()-last_completed>=AUTO_GAP_US) {
                measure(false); last_completed=platform_ticks();
            }
        } else if(reference_request) { reference_request=false; references(); }
        else if(trace_request) { trace_request=false; measure(true); }
        else if(request) { request=false; measure(false); }
    }
}
#ifndef JAC_HOST_TEST
void main(void) { jrlc_setup(); for (;;) jrlc_loop(); }
#endif
