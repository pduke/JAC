/* JAC - Paul Duke - MIT. jrlc-34: resistance and first capacitance bench test.
 * Measurement topology inspired by the AVR TransistorTester of Markus
 * Frejek and Karl-Heinz Kübbeler; this implementation is independently written.
 */
#include "platform.h"
#include "jac-client.h"
#include <stdbool.h>
enum { STATUS=1, RESULT=2, BIN=3, CAP_RESULT=4, CAP_BIN=5, L_RESULT=6, L_DCR=7, MEASURE=110, AUTO=111, ADC_TEST=112, TRACE=113, CAP_MEASURE=114, CAP_LOW=115, CAP_AUTO=116, L_MEASURE=117, L_LOW=118, L_DIAGNOSTIC=119 };
static bool ready, paint_pending, request, reference_request, trace_request, cap_request, l_request;
static bool auto_mode, toggle_pending;
static uint8_t cap_range, ind_range;
static uint32_t last_probe, last_completed;
#define AUTO_GAP_US 500000UL
enum { ST_READY, ST_MEASURE, ST_COMPLETE, ST_CONTINUOUS, ST_OPEN,
       ST_AUTO_OPEN, ST_DRAIN, ST_ADC, ST_INVALID, ST_STOPPED, ST_REF, ST_REF_OK, ST_REF_ERR, ST_CAP, ST_CAP_OK, ST_CAP_TIMEOUT, ST_CAP_PRE_TIMEOUT, ST_L, ST_L_OK, ST_L_TIMEOUT, ST_L_LOW, ST_L_INVALID, ST_L_DIAG };
static uint8_t last_status;

static char buf[96];
static ProbeTrace trace;
/* Keep the captured and converted values independent of the foreground
 * formatting scratch/automatic variables on XC8. */
static CapProbe cap;
static IndProbe ind;
static uint32_t ind_uh, ind_dcr;
static volatile uint32_t cap_ticks, cap_raw_pf, cap_pf;
static void send(void) { jac_send(); }
static void line(void) { jac_newline(); send(); }
static void centered(uint16_t id,const char *s)
{
    jac_addtext(id,s); jac_weight(1); jac_gravity(JAC_CENTER);
    if(id==RESULT || id==BIN || id==CAP_RESULT || id==CAP_BIN || id==L_RESULT || id==L_DCR) jac_size(JAC_LARGE);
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
    case ST_CAP: set(STATUS,"Measuring capacitance..."); break;
    case ST_CAP_OK: set(STATUS,"Capacitance test complete"); break;
    case ST_CAP_PRE_TIMEOUT: set(STATUS,"Capacitor precharge timeout"); break;
    case ST_L: set(STATUS,"Measuring inductance timing..."); break;
    case ST_L_OK: set(STATUS,"Inductance test complete"); break;
    case ST_L_DIAG: set(STATUS,"DAC 26 diagnostic complete - see log"); break;
    case ST_L_LOW: set(STATUS,"L below timing range"); break;
    case ST_L_INVALID: set(STATUS,"L ADC / threshold out of range"); break;
    case ST_L_TIMEOUT: set(STATUS,"L capture timeout / range"); break;
    case ST_CAP_TIMEOUT: set(STATUS,"Capacitance timeout / range"); break;
    default: set(STATUS,"Ready - unpowered components only"); break;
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
    jac_addbutton(CAP_AUTO,"Measure capacitance (auto)"); jac_weight(1); send(); line();
    jac_addbutton(CAP_LOW,"C: 680 ohms"); jac_weight(1); send();
    jac_addbutton(CAP_MEASURE,"C: 470k ohms"); jac_weight(1); send(); line();
    centered(0,"Capacitance estimate"); centered(CAP_RESULT,"--");
    centered(0,"Nearest capacitor code (E12)"); centered(CAP_BIN,"--");
    centered(0,"L test (diode fitted)");
    jac_addbutton(L_MEASURE,"L: 680 ohms"); jac_weight(1); send();
    jac_addbutton(L_LOW,"L: 330 ohms"); jac_weight(1); send(); line();
    jac_addbutton(L_DIAGNOSTIC,"L: 330 ohms, DAC 26 test"); jac_weight(1); send(); line();
    centered(0,"Inductance estimate"); centered(L_RESULT,"--");
    centered(0,"Winding DC resistance"); centered(L_DCR,"--");
    centered(STATUS,"Ready - unpowered components only"); last_status=ST_READY;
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
    status(ST_REF); set(L_RESULT,"--"); set(L_DCR,"--");
    set(RESULT,"--"); set(BIN,"--"); set(CAP_RESULT,"--"); set(CAP_BIN,"--");
    if(probe_references(&trace)) { status(ST_REF_ERR); return; }
    jac_logwrite("\njrlc-34: internal ADC test, AVDD reference, Fosc/64, no averaging\n"); send();
    log_samples("FVR 1.024 V: ",trace.source);
    log_samples("FVR 2.048 V: ",trace.high);
    log_samples("AVSS: ",trace.low);
    status(ST_REF_OK);
}
/* Vthreshold/VDD=20/32; t=-RC ln(1-20/32), SMT 8 MHz.
 * C(pF)=ticks*0.272372688... for R=467900 ohms, or
 * ticks*189.3657964... for R=673 ohms. Q16 fractional
 * multipliers avoid division and fit uint32_t for 24-bit counts.
 * Low range deliberately excludes the additional GPIO resistance. */
uint32_t jrlc_cap_pf(uint32_t ticks,uint8_t range)
{
    if(ticks>0xffffffUL || range>1u) return 0;
    uint32_t frac=range?17850UL:23973UL;
    uint32_t pf=(ticks>>16)*frac+(((ticks&0xffffUL)*frac+32768UL)>>16);
    if(!range) pf+=ticks*189UL;
    return pf;
}
/* Bench correction: low range 0.9425 (Q16=61768); high range
 * subtract 42 pF fixture baseline, clamp to zero. No high-range gain. */
uint32_t jrlc_cap_correct(uint32_t pf,uint8_t range)
{
    if(range==1u) return pf>42UL?pf-42UL:0;
    if(range) return 0;
    return (pf>>16)*61768UL+(((pf&0xffffUL)*61768UL+32768UL)>>16);
}
/* Standard three-digit pF marking, nearest E12 value with lower
 * value on tie. Below 10 pF a suggested bin is not meaningful here. */
uint16_t jrlc_cap_code(uint32_t pf)
{
    static const uint8_t e12[]={10,12,15,18,22,27,33,39,47,56,68,82,100};
    if(pf<10UL) return 0;
    uint32_t scale=1, error=UINT32_MAX;
    uint8_t exponent=0;
    uint16_t best=0;
    while(pf/scale>=100UL) { scale*=10UL; ++exponent; }
    for(uint8_t i=0;i<sizeof(e12);i++) {
        if(scale>UINT32_MAX/e12[i]) break;
        uint32_t v=scale*e12[i], d=v>pf?v-pf:pf-v;
        if(d<error) {
            error=d;
            best=e12[i]==100u?(uint16_t)(101u+exponent):(uint16_t)(e12[i]*10u+exponent);
        }
    }
    return best;
}
static void cap_text(uint32_t pf)
{
    char *b;
    if(pf<1000UL) { b=number(buf,pf); append(b," pF"); return; }
    if(pf<1000000UL) {
        uint32_t tenth=(pf+50UL)/100UL;
        b=number(buf,tenth/10UL);
        *b++='.'; *b++=(char)('0'+tenth%10UL);
        append(b," nF"); return;
    }
    uint32_t hundredth=(pf+5000UL)/10000UL;
    b=number(buf,hundredth/100UL);
    *b++='.'; *b++=(char)('0'+(hundredth/10UL)%10UL); *b++=(char)('0'+hundredth%10UL);
    append(b," uF");
}
static int capture_cap(uint8_t range)
{
    cap.ticks=cap.pre_us=cap.pre_drain_us=0;
    cap.initial_high=cap.initial_low=cap.charged_adc=cap.drained_adc=0;
    cap.pre_adc=cap.pre_drain_adc=0;
    int rc=probe_capacitance(range,&cap);
    cap_ticks=cap.ticks;
    cap_raw_pf=rc?0:jrlc_cap_pf(cap_ticks,range);
    cap_pf=jrlc_cap_correct(cap_raw_pf,range);
    jac_logwrite(range?"\njrlc-34: C test, 467900 ohms, DAC 20/32, SMT 8 MHz\n":"\njrlc-34: C test, 673 ohms, DAC 20/32, SMT 8 MHz\n"); send();
    char *b=append(buf,"Initial ADC: ");
    b=number(b,cap.initial_high); b=append(b,", "); b=number(b,cap.initial_low);
    b=append(b,", final drain ADC: "); b=number(b,cap.drained_adc);
    append(b,"\n"); jac_logwrite(buf); send();
    b=append(buf,"Precharge ADC: "); b=number(b,cap.pre_adc);
    b=append(b,", us: "); b=number(b,cap.pre_us);
    b=append(b,", pre drain ADC: "); b=number(b,cap.pre_drain_adc);
    b=append(b,", us: "); b=number(b,cap.pre_drain_us);
    append(b,"\n"); jac_logwrite(buf); send();
    if(rc) {
        status(rc==-2?ST_DRAIN:(rc==-3?ST_CAP_TIMEOUT:(rc==-4?ST_CAP_PRE_TIMEOUT:ST_ADC)));
        return rc;
    }
    b=append(buf,"SMT ticks: "); b=number(b,cap_ticks);
    b=append(b,", post-capture ADC: "); b=number(b,cap.charged_adc);
    b=append(b,", raw pF: "); b=number(b,cap_raw_pf);
    b=append(b,", cal pF: "); b=number(b,cap_pf);
    append(b,"\n"); jac_logwrite(buf); send();
    return 0;
}
static void measure_cap(uint8_t range)
{
    status(ST_CAP); set(L_RESULT,"--"); set(L_DCR,"--"); set(CAP_RESULT,"--"); set(CAP_BIN,"--");
    set(RESULT,"--"); set(BIN,"--");
    if(range==2u) {
        jac_logwrite("\njrlc-34: automatic C range (680 ohms probe)\n"); send();
        if(capture_cap(0)) return;
        /* Use the fast range result itself for large caps; rerange only
         * when the first count is too small for useful resolution. */
        if(cap_ticks<=1000UL && capture_cap(1)) return;
    } else if(capture_cap(range)) return;
    cap_text(cap_pf); set(CAP_RESULT,buf);
    uint16_t code=jrlc_cap_code(cap_pf);
    if(code) number(buf,code); else append(buf,"--");
    set(CAP_BIN,buf);
    char *b=append(buf,"Capacitor bin: ");
    if(code) b=number(b,code); else b=append(b,"--");
    append(b,"\n"); jac_logwrite(buf); send();
    status(ST_CAP_OK);
}
/* RL timing conversion, one capture, experimental zero correction.
 * ADC full scale and DAC reference share AVDD. R_total = Rref * 4095 /
 * (sense-sink). V_final is TP2; threshold is DAC 22/32 AVDD.
 * -ln(1-x) = 2*(z + z^3/3 + ...), z=x/(2-x).
 * Q15 rounded integer series avoids a floating point library. */
static uint32_t ind_corrected_ticks(uint32_t ticks)
{
    return ticks>JRLC_L_ZERO_TICKS?ticks-JRLC_L_ZERO_TICKS:0;
}
int jrlc_inductance(const IndProbe *p,uint8_t range,uint32_t *uh,uint32_t *dcr_tenths)
{
    *uh=*dcr_tenths=0;
    if(range>JRLC_L_DIAG_RANGE || p->ticks>JRLC_L_MAX_TICKS || p->source>4095u ||
       p->sense>4095u || p->sink>500u || p->source+4u<p->sense ||
       p->sense<JRLC_L_THRESHOLD+128UL || p->sense<=p->sink) return -1;
    uint16_t diff=p->sense-p->sink;
    uint32_t ref=range?3303UL:6730UL;
    uint16_t coil=p->source>p->sense?p->source-p->sense:0;
    *dcr_tenths=(ref*coil+diff/2u)/diff;
    if(range==JRLC_L_DIAG_RANGE) return 0; /* DCR only, unknown zero offset */
    if(p->ticks<JRLC_L_MIN_TICKS) return 0; /* quantization/propagation delay dominate */
    uint32_t total=(ref*4095UL+5UL*diff)/(10UL*diff);
    uint32_t div=2UL*p->sense-JRLC_L_THRESHOLD;
    uint32_t z=(JRLC_L_THRESHOLD*32768UL+div/2UL)/div;
    uint32_t z2=(z*z+16384UL)>>15;
    uint32_t term=z, sum=z;
    for(uint8_t k=3;k<=41u;k+=2u) {
        term=(term*z2+16384UL)>>15;
        sum+=(term+k/2u)/k;
    }
    uint32_t logq=sum*2UL;
    uint32_t n=ind_corrected_ticks(p->ticks)*total;
    /* ticks*R/(32*ln) in uH; use split division to avoid overflow. */
    *uh=(n/logq)*(32768UL/JRLC_L_SMT_MHZ)+((n%logq)*(32768UL/JRLC_L_SMT_MHZ)+logq/2UL)/logq;
    return 1;
}
static void ind_text(uint32_t uh)
{
    char *b;
    if(uh<1000UL) { b=number(buf,uh); append(b," uH"); return; }
    if(uh<1000000UL) {
        uint32_t h=(uh+5UL)/10UL;
        b=number(buf,h/100UL); *b++='.';
        *b++=(char)('0'+(h/10UL)%10UL); *b++=(char)('0'+h%10UL);
        append(b," mH"); return;
    }
    uint32_t m=(uh+500UL)/1000UL;
    b=number(buf,m/1000UL); *b++='.';
    *b++=(char)('0'+(m/100UL)%10UL);
    *b++=(char)('0'+(m/10UL)%10UL); *b++=(char)('0'+m%10UL);
    append(b," H");
}
static void measure_ind(uint8_t range)
{
    status(ST_L); set(L_RESULT,"--"); set(L_DCR,"--");
    set(RESULT,"--"); set(BIN,"--"); set(CAP_RESULT,"--"); set(CAP_BIN,"--");
    ind.ticks=ind.drain_us=0;
    ind.initial_high=ind.initial_low=ind.source=ind.sense=ind.sink=ind.final_high=ind.final_low=0;
    int rc=probe_inductance(range,&ind);
    if(range==JRLC_L_DIAG_RANGE) jac_logwrite("\njrlc-34: L diagnostic, 330.3 ohms, DAC 26/32, SMT 32 MHz, raw ticks\n");
    else jac_logwrite(range?"\njrlc-34: L test, 330.3 ohms, DAC 22/32, SMT 32 MHz, zero -7 ticks\n":"\njrlc-34: L test, 673 ohms, DAC 22/32, SMT 32 MHz, zero -7 ticks\n");
    send();
    char *b=append(buf,"Initial ADC (TP1, TP2): ");
    b=number(b,ind.initial_high); b=append(b,", "); b=number(b,ind.initial_low);
    append(b,"\n"); jac_logwrite(buf); send();
    b=append(buf,"SMT ticks: "); b=number(b,ind.ticks);
    append(b,"\n"); jac_logwrite(buf); send();
    b=append(buf,"Post ADC (TP1, TP2, sink): ");
    b=number(b,ind.source); b=append(b,", "); b=number(b,ind.sense);
    b=append(b,", "); b=number(b,ind.sink); append(b,"\n"); jac_logwrite(buf); send();
    b=append(buf,"Final ADC (TP1, TP2): ");
    b=number(b,ind.final_high); b=append(b,", "); b=number(b,ind.final_low);
    b=append(b,", drain us: "); b=number(b,ind.drain_us);
    append(b,"\n"); jac_logwrite(buf); send();
    if(rc) { status(rc==-2?ST_DRAIN:(rc==-3?ST_L_TIMEOUT:ST_ADC)); return; }
    rc=jrlc_inductance(&ind,range,&ind_uh,&ind_dcr);
    if(rc<0) { status(ST_L_INVALID); return; }
    if(range!=JRLC_L_DIAG_RANGE) {
        b=append(buf,"Corrected ticks: "); b=number(b,ind_corrected_ticks(ind.ticks));
        append(b,"\n"); jac_logwrite(buf); send();
    }
    b=number(buf,ind_dcr/10UL); *b++='.'; *b++=(char)('0'+ind_dcr%10UL);
    append(b," ohms"); set(L_DCR,buf);
    b=append(buf,"Winding resistance (0.1 ohm): "); b=number(b,ind_dcr);
    append(b,"\n"); jac_logwrite(buf); send();
    if(range==JRLC_L_DIAG_RANGE) { status(ST_L_DIAG); return; }
    if(!rc) { status(ST_L_LOW); return; }
    b=append(buf,"Estimated uH: "); b=number(b,ind_uh);
    append(b,"\n"); jac_logwrite(buf); send();
    ind_text(ind_uh); set(L_RESULT,buf); status(ST_L_OK);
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
        set(L_RESULT,"--"); set(L_DCR,"--"); set(CAP_RESULT,"--"); set(CAP_BIN,"--");
        status(ST_MEASURE);
        jac_logwrite("\njrlc-34: first sample, no averaging; low range zero -0.4 ohm\nRange, direction, source ADC, high ADC, low ADC, cal ohms\n"); send();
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
        char *b=append(buf,"jrlc-34: ");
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
    request=trace_request=reference_request=cap_request=l_request=false;
    if(auto_mode) {
        set(L_RESULT,"--"); set(L_DCR,"--"); set(CAP_RESULT,"--"); set(CAP_BIN,"--");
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
        probe_idle(); ready=paint_pending=request=reference_request=trace_request=cap_request=l_request=auto_mode=toggle_pending=false;
        last_probe=platform_ticks()-PLATFORM_TICK_HZ;
    } else if(action==JAC_DATETIME && !ready) paint_pending=true;
    else if(action==JAC_ACTION && ready) {
        if(id==AUTO) toggle_pending=!toggle_pending;
        else if(!auto_mode) {
            if(id==MEASURE) request=true;
            else if(id==ADC_TEST) reference_request=true;
            else if(id==TRACE) trace_request=true;
            else if(id==L_MEASURE || id==L_LOW || id==L_DIAGNOSTIC) { ind_range=id==L_DIAGNOSTIC?JRLC_L_DIAG_RANGE:(id==L_LOW?1u:0u); l_request=true; }
            else if(id==CAP_MEASURE || id==CAP_LOW || id==CAP_AUTO) { cap_range=id==CAP_AUTO?2u:(id==CAP_MEASURE?1u:0u); cap_request=true; }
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
        } else if(l_request) { l_request=false; measure_ind(ind_range); }
        else if(cap_request) { cap_request=false; measure_cap(cap_range); }
        else if(reference_request) { reference_request=false; references(); }
        else if(trace_request) { trace_request=false; measure(true); }
        else if(request) { request=false; measure(false); }
    }
}
#ifndef JAC_HOST_TEST
void main(void) { jrlc_setup(); for (;;) jrlc_loop(); }
#endif
