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
static void feed(const char *s){rx=s;jrlc_loop();assert(!*rx);rx="";}
static void clear(void){used=0;tx[0]=0;calls=high_calls=0;}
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
    assert(strstr(tx,"Resistance meter"));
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
    clear();mode=0;button(111);
    assert(calls==2 && field(2,"673") && field(1,"Continuous measurement"));
    assert(strstr(tx,"Stop Continuous") && !strstr(tx,"Source: ") && !field(2,"--"));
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
    puts("jrlc-22: manual/trace, continuous start/stop/open/recovery, E24, resistance, zero, ADC, disconnect passed");
    return 0;
}
