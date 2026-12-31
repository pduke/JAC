/* JAC - Paul Duke - MIT. Host bench-test protocol and arithmetic. */
#include "platform.h"
#include "jac-client.h"
#include "jac-client-keywords.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#define W(k) JAC_WIRE_WORD(k)
static const char *rx="";
static char tx[16000];
static unsigned used, calls, high_calls;
static int mode;
static int cap_mode;
static unsigned cap_calls, ind_calls;
static int ind_mode;
static uint8_t ind_last_range;
static uint32_t ind_mock_ticks;
static uint8_t cap_last_range;
static uint32_t mock_ticks=367144UL, mock_low_ticks;
static uint32_t now=1000000UL;
void platform_init(void){}
void probe_idle(void){}
uint32_t platform_ticks(void){return now;}
int jac_read(void){return *rx?(unsigned char)*rx++:-1;}
int jac_write(uint8_t c){assert(used+1<sizeof tx);tx[used++]=(char)c;tx[used]=0;return 0;}
int probe_read(uint8_t range,uint8_t reverse,Probe *p,ProbeTrace *trace)
{
    ++calls; if(range) ++high_calls;
    if(mode==3) return -2;
    p->source=4000;p->low=100;
    if(mode==2) p->high=4000;
    else if(mode==1) p->high=range?2050:3996;
    else if(mode==4) {p->source=3852;p->high=117;p->low=reverse?94:93;}
    else if(mode==5) {p->high=100;p->low=100;}
    else if(mode==6) {p->source=3852;p->high=95;p->low=93;}
    else if(mode==7) {p->source=3995;p->high=2387;p->low=40;}
    else if(mode==8) {p->high=3086;}
    else p->high=2050;
    for(uint8_t i=0;i<TRACE_COUNT;i++) {
        trace->source[i]=p->source-i;
        trace->high[i]=p->high-i;
        trace->low[i]=p->low+i;
    }
    (void)reverse; return 0;
}
int probe_references(ProbeTrace *trace)
{
    if(mode==3) return -1;
    for(uint8_t i=0;i<TRACE_COUNT;i++) {
        trace->source[i]=1270+i; trace->high[i]=2540+i; trace->low[i]=0;
    }
    return 0;
}
int probe_capacitance(uint8_t range,CapProbe *p)
{
    ++cap_calls; cap_last_range=range;
    p->initial_high=0; p->initial_low=0; p->drained_adc=0;
    p->ticks=(!range && mock_low_ticks)?mock_low_ticks:mock_ticks; p->charged_adc=2570;
    p->pre_adc=cap_mode==-4?4080:4092; p->pre_drain_adc=2;
    p->pre_us=6500UL; p->pre_drain_us=5800UL;
    return cap_mode;
}
int probe_inductance(uint8_t range,IndProbe *p)
{
    ++ind_calls; ind_last_range=range;
    p->initial_high=p->initial_low=0;
    p->ticks=ind_mode?0:(ind_mock_ticks?ind_mock_ticks:(range?691:291));
    p->source=range?3671:3865; p->sense=range?3187:3589; p->sink=range?158:87;
    if(range==JRLC_L_DIAG_RANGE) { p->source=3610; p->sense=3589; p->sink=178; }
    p->final_high=0; p->final_low=2; p->drain_us=680;
    return ind_mode;
}
static void feed(const char *s){rx=s;jrlc_loop();assert(!*rx);rx="";}
static void clear(void){used=0;tx[0]=0;calls=high_calls=cap_calls=ind_calls=0;}
static void key(void){feed("{\"" W(REP) "\":\"" W(ACTION) "\",\"" W(ID) "\":\"110\"}\n");}
static void button(unsigned id)
{
    char b[128];
    snprintf(b,sizeof b,"{\"" W(REP) "\":\"" W(ACTION) "\",\"" W(ID) "\":\"%u\"}\n",id);
    feed(b);
}
static int field(unsigned id,const char *v)
{
    char b[150];
    snprintf(b,sizeof b,"{\"" W(REQ) "\":\"" W(SETTEXT) "\",\"" W(ID) "\":\"%u\",\"" W(TEXT) "\":\"%s\"}",id,v);
    return strstr(tx,b)!=NULL;
}
int main(void)
{
    assert(jrlc_cap_pf(0,1)==0);
    assert(jrlc_cap_pf(367144UL,1)==99999UL);
    assert(jrlc_cap_pf(0xffffffUL,1)==4569600UL);
    assert(jrlc_cap_pf(392617UL,1)==106937UL);
    assert(jrlc_cap_pf(397793UL,1)==108347UL);
    assert(jrlc_cap_pf(0x1000000UL,1)==0);
    assert(jrlc_cap_pf(4827UL,0)==914069UL);
    assert(jrlc_cap_pf(0xffffffUL,0)==3177030723UL);
    assert(jrlc_cap_pf(1000UL,2)==0);
    assert(jrlc_cap_correct(41UL,1)==0);
    assert(jrlc_cap_correct(42UL,1)==0);
    assert(jrlc_cap_correct(43UL,1)==1);
    assert(jrlc_cap_correct(10509802UL,0)==9905540UL);
    assert(jrlc_cap_correct(3177030723UL,0)==2994366969UL);
    assert(jrlc_cap_code(0)==0 && jrlc_cap_code(9)==0);
    assert(jrlc_cap_code(10)==100 && jrlc_cap_code(11)==100);
    assert(jrlc_cap_code(22)==220 && jrlc_cap_code(990)==102);
    assert(jrlc_cap_code(1000)==102 && jrlc_cap_code(4700)==472);
    assert(jrlc_cap_code(10360)==103 && jrlc_cap_code(105181)==104);
    assert(jrlc_cap_code(961000)==105 && jrlc_cap_code(9905540)==106);
    assert(jrlc_cap_code(22000000UL)==226);
    assert(jrlc_cap_code(UINT32_MAX)==398);
    uint32_t uh=0, dcr=0;
    IndProbe ip={0};
    ip.ticks=291; ip.source=3865; ip.sense=3589; ip.sink=87;
    assert(jrlc_inductance(&ip,0,&uh,&dcr)==1 && uh==4549 && dcr==530);
    ip.ticks=8; assert(jrlc_inductance(&ip,0,&uh,&dcr)==0 && !uh && dcr==530);
    ip.ticks=691; ip.source=3671; ip.sense=3187; ip.sink=158;
    assert(jrlc_inductance(&ip,1,&uh,&dcr)==1 && uh==4443 && dcr==528);
    assert(jrlc_inductance(&ip,3,&uh,&dcr)==-1 && !uh && !dcr);
    ip.sense=2048; assert(jrlc_inductance(&ip,1,&uh,&dcr)==-1);
    ip.sense=3200; ip.ticks=800001UL;
    assert(jrlc_inductance(&ip,1,&uh,&dcr)==-1);
    ip.ticks=800000UL; ip.source=2944; ip.sense=2944; ip.sink=500;
    assert(jrlc_inductance(&ip,0,&uh,&dcr)==1 && uh>0 && !dcr);
    /* Actual 220 uH bench readings and both shorted ranges. */
    ip.source=3848; ip.sense=3831; ip.sink=94; ip.ticks=20;
    assert(jrlc_inductance(&ip,0,&uh,&dcr)==1 && uh==225 && dcr==31);
    ip.source=3611; ip.sense=3582; ip.sink=178; ip.ticks=30;
    assert(jrlc_inductance(&ip,1,&uh,&dcr)==1 && uh==185 && dcr==28);
    ip.ticks=15;
    assert(jrlc_inductance(&ip,1,&uh,&dcr)==0 && !uh && dcr==28);
    ip.ticks=16;
    assert(jrlc_inductance(&ip,1,&uh,&dcr)==1 && uh==72);
    ip.source=3846; ip.sense=3844; ip.sink=94; ip.ticks=7;
    assert(jrlc_inductance(&ip,0,&uh,&dcr)==0 && !uh && dcr==4);
    ip.source=3609; ip.sense=3604; ip.sink=179;
    assert(jrlc_inductance(&ip,1,&uh,&dcr)==0 && !uh && dcr==5);
    ip.ticks=0;
    assert(jrlc_inductance(&ip,1,&uh,&dcr)==0 && !uh);
    uint32_t r=0;
    Probe p={4000,2050,100};
    assert(jrlc_resistance(&p,0,0,&r)==1 && r==673);
    assert(jrlc_resistance(&p,1,0,&r)==1 && r==467900);
    assert(jrlc_resistance(&p,1,1,&r)==1 && r==468800);
    p.high=100;assert(jrlc_resistance(&p,0,0,&r)==1 && r==0);
    p.high=4000;assert(jrlc_resistance(&p,0,0,&r)==0);
    p.high=3984;p.low=0;assert(jrlc_resistance(&p,1,1,&r)==1 && r==116731200);
    p.source=100;assert(jrlc_resistance(&p,1,1,&r)==-1);
    jrlc_setup();jrlc_loop();assert(strstr(tx,W(DATETIME)));
    clear();
    feed("{\"" W(REP) "\":\"" W(DATETIME) "\",\"" W(YEAR) "\":\"2026\",\"" W(MONTH) "\":\"12\",\"" W(DAY) "\":\"29\",\"" W(HOUR) "\":\"12\",\"" W(MINUTE) "\":\"0\",\"" W(SECOND) "\":\"0\",\"" W(WEEKDAY) "\":\"2\"}\n");
    assert(strstr(tx,"Resistance meter") && strstr(tx,"L: 330 ohms, DAC 26 test"));
    clear();key();assert(calls==2 && !high_calls && field(2,"673"));
    assert(field(3,"680 ohms") && strstr(tx,"first sample") && !strstr(tx,"Source: "));
    clear();button(113);assert(calls==2 && field(2,"673"));
    assert(strstr(tx,"Source: 4000, 3999, 3998, 3997, 3996, 3995, 3994, 3993, 3992, 3991"));
    assert(strstr(tx,"High:   2050, 2049, 2048, 2047, 2046, 2045, 2044, 2043, 2042, 2041"));
    assert(strstr(tx,"Low:    100, 101, 102, 103, 104, 105, 106, 107, 108, 109"));
    clear();mode=4;key();assert(calls==2 && field(2,"3.9") && field(3,"3.9 ohms"));
    assert(strstr(tx,"680, forward, 3852, 117, 93, 3.9"));
    assert(strstr(tx,"680, reverse, 3852, 117, 94, 3.7"));
    clear();mode=5;key();assert(calls==2 && field(2,"0.0") && field(3,"--"));
    clear();mode=6;key();assert(calls==2 && field(2,"0.0") && field(3,"--"));
    clear();mode=7;key();assert(calls==2 && field(2,"982"));
    clear();mode=8;key();assert(calls==2 && field(3,"2.2 kOhm"));
    clear();mode=1;key();assert(calls==3 && high_calls==2 && field(2,"467900") && field(3,"470 kOhm"));
    clear();mode=2;key();assert(field(1,"Open / out of range"));
    clear();mode=3;key();assert(field(1,"Not discharged"));
    clear();mode=0;
    feed("{\"" W(REP) "\":\"" W(ACTION) "\",\"" W(ID) "\":\"112\"}\n");
    assert(!calls && strstr(tx,"FVR 1.024 V: 1270, 1271") && strstr(tx,"FVR 2.048 V: 2540, 2541") && strstr(tx,"AVSS: 0, 0") && field(1,"Reference test complete - see log"));
    clear();mode=3;
    feed("{\"" W(REP) "\":\"" W(ACTION) "\",\"" W(ID) "\":\"112\"}\n");
    assert(!calls && field(1,"ADC reference error"));
    clear();button(114);
    assert(cap_calls==1 && cap_last_range==1 && !calls && field(4,"100.0 nF") && field(5,"104") && field(1,"Capacitance test complete"));
    assert(strstr(tx,"Capacitor bin: 104"));
    assert(strstr(tx,"Precharge ADC: 4092, us: 6500, pre drain ADC: 2, us: 5800"));
    assert(strstr(tx,"SMT ticks: 367144, post-capture ADC: 2570, raw pF: 99999, cal pF: 99957"));
    clear();mock_ticks=392617UL;button(114);
    assert(cap_calls==1 && field(4,"106.9 nF") && strstr(tx,"SMT ticks: 392617, post-capture ADC: 2570, raw pF: 106937, cal pF: 106895"));
    clear();mock_ticks=397793UL;button(114);
    assert(cap_calls==1 && field(4,"108.3 nF") && strstr(tx,"SMT ticks: 397793, post-capture ADC: 2570, raw pF: 108347, cal pF: 108305"));
    clear();mock_ticks=4827UL;button(115);
    assert(cap_calls==1 && cap_last_range==0 && field(4,"861.5 nF"));
    assert(strstr(tx,"C test, 673 ohms") && strstr(tx,"SMT ticks: 4827, post-capture ADC: 2570, raw pF: 914069, cal pF: 861514"));
    clear();mock_low_ticks=582UL;mock_ticks=386172UL;button(116);
    assert(cap_calls==2 && cap_last_range==1 && field(4,"105.1 nF") && field(5,"104"));
    assert(strstr(tx,"automatic C range") && strstr(tx,"C test, 673 ohms") && strstr(tx,"C test, 467900 ohms"));
    clear();mock_low_ticks=0;mock_ticks=55500UL;button(116);
    assert(cap_calls==1 && cap_last_range==0 && field(4,"9.91 uF") && field(5,"106") && !strstr(tx,"C test, 467900 ohms"));
    clear();mock_low_ticks=1UL;mock_ticks=153UL;button(116);
    assert(cap_calls==2 && cap_last_range==1 && field(4,"0 pF") && field(5,"--"));
    mock_low_ticks=0;mock_ticks=367144UL;
    clear();cap_mode=-3;button(114);
    assert(cap_calls==1 && field(4,"--") && field(5,"--") && field(1,"Capacitance timeout / range"));
    clear();cap_mode=-2;button(114);assert(cap_calls==1 && field(1,"Not discharged"));
    clear();cap_mode=-1;button(114);assert(cap_calls==1 && field(1,"ADC error"));
    clear();cap_mode=-4;button(115);
    assert(cap_calls==1 && field(4,"--") && field(1,"Capacitor precharge timeout"));
    assert(strstr(tx,"Precharge ADC: 4080") && !strstr(tx,"SMT ticks: "));
    cap_mode=0;
    clear();button(117);
    assert(ind_calls==1 && !ind_last_range && !calls && !cap_calls && field(6,"4.55 mH"));
    assert(field(7,"53.0 ohms") && field(2,"--") && field(4,"--") && field(1,"Inductance test complete"));
    assert(strstr(tx,"SMT ticks: 291") && strstr(tx,"Post ADC (TP1, TP2, sink): 3865, 3589, 87"));
    assert(strstr(tx,"Corrected ticks: 284") && strstr(tx,"Estimated uH: 4549") && strstr(tx,"L test, 673 ohms, DAC 22/32, SMT 32 MHz"));
    assert(strstr(tx,"Final ADC (TP1, TP2): 0, 2, drain us: 680"));
    clear();button(118);
    assert(ind_calls==1 && ind_last_range==1 && field(6,"4.44 mH") && field(7,"52.8 ohms"));
    assert(strstr(tx,"L test, 330.3 ohms, DAC 22/32, SMT 32 MHz") && strstr(tx,"Estimated uH: 4443"));
    clear();ind_mock_ticks=7;button(118);
    assert(ind_calls==1 && field(6,"--") && field(7,"52.8 ohms") && field(1,"L below timing range") && strstr(tx,"Corrected ticks: 0"));
    ind_mock_ticks=0;
    clear();ind_mock_ticks=19;button(119);
    assert(ind_calls==1 && ind_last_range==2 && field(6,"--") && field(7,"2.0 ohms"));
    assert(strstr(tx,"DAC 26/32, SMT 32 MHz, raw ticks") && strstr(tx,"SMT ticks: 19"));
    assert(!strstr(tx,"Corrected ticks:") && !strstr(tx,"Estimated uH:") && field(1,"DAC 26 diagnostic complete - see log"));
    clear();ind_mock_ticks=7;button(119);
    assert(ind_calls==1 && strstr(tx,"SMT ticks: 7") && field(6,"--"));
    ind_mock_ticks=0;
    clear();ind_mode=-3;button(119);
    assert(ind_calls==1 && field(6,"--") && field(1,"L capture timeout / range"));
    clear();ind_mode=-3;button(117);
    assert(ind_calls==1 && field(6,"--") && field(1,"L capture timeout / range"));
    clear();ind_mode=-2;button(117);
    assert(ind_calls==1 && field(6,"--") && field(1,"Not discharged"));
    clear();ind_mode=-1;button(117);
    assert(ind_calls==1 && field(6,"--") && field(1,"ADC error"));
    ind_mode=0;
    clear();mode=0;button(111);
    assert(calls==2 && field(2,"673") && field(1,"Continuous measurement"));
    assert(strstr(tx,"Stop Continuous") && !strstr(tx,"Source: ") && !field(2,"--"));
    clear();button(114);button(115);button(116);button(117);button(118);button(119);assert(!calls && !used && !cap_calls && !ind_calls);
    clear();jrlc_loop();assert(!calls && !used);
    now+=499999UL;jrlc_loop();assert(!calls && !used);
    ++now;jrlc_loop();assert(calls==2 && field(2,"673") && !field(1,"Continuous measurement") && !field(2,"--"));
    clear();mode=2;now+=500000UL;jrlc_loop();
    assert(calls==3 && field(1,"Continuous - open / out of range") && field(2,"--") && field(3,"--"));
    clear();now+=500000UL;jrlc_loop();assert(calls==3 && !used);
    clear();mode=4;now+=500000UL;jrlc_loop();
    assert(calls==2 && field(2,"3.9") && field(3,"3.9 ohms") && field(1,"Continuous measurement"));
    clear();button(111);assert(!calls && strstr(tx,"Start Continuous") && field(1,"Continuous stopped"));
    clear();now+=1000000UL;jrlc_loop();assert(!calls && !used);
    button(111);assert(calls==2);
    clear();feed("{\"" W(REP) "\":\"" W(DISCONNECT) "\"}\n");
    key();now+=1000000UL;jrlc_loop();assert(!calls);
    puts("jrlc-34: 32 MHz L SMT, -7 tick zero, DAC 22/32, two L ranges plus raw DAC 26/32 diagnostic, inductance and DCR arithmetic, low/invalid range, diagnostic/log/errors, C E12 code/autorange/calibration, conditioning log/errors, two C ranges/arithmetic/timeout, manual/trace, continuous start/stop/open/recovery, E24, resistance, zero, ADC, disconnect passed");
    return 0;
}
