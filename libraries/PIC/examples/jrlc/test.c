/* JAC - Paul Duke - MIT. Host integration test using simulated acquisition. */
#include "platform.h"
#include "jac-client.h"
#include "jac-client-keywords.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#define W(k) JAC_WIRE_WORD(k)
static char tx[32768];
static unsigned used;
static const char *rx="";
static uint32_t now,raw=8631;
static unsigned starts;
static int adc=0,capture=1,charging,sinking,precharging;
static unsigned precharges;
void platform_init(void) {}
uint32_t platform_ticks(void) { return now; }
void rc_stop(void) { charging=0; precharging=0; sinking=1; }
void rc_precharge(void) { assert(sinking && !charging && !precharging); sinking=0; precharging=1; precharges++; }
void rc_start(void) { assert(!charging && sinking && !precharging && adc==0); sinking=0; charging=1; starts++; }
int rc_adc(void) { assert(!charging && (sinking || precharging)); return adc; }
int rc_capture(uint32_t *t) { assert(charging && !sinking); *t=raw; return capture; }
int jac_read(void) { return *rx?(unsigned char)*rx++:-1; }
int jac_write(uint8_t c) { assert(used+1<sizeof tx); tx[used++]=(char)c; tx[used]=0; return 0; }
static void clear(void) { used=0; tx[0]=0; }
static void advance(uint32_t delta) { now+=delta; jrlc_loop(); }
static void feed(const char *s) { rx=s; jrlc_loop(); assert(!*rx); rx=""; }
static void key(void) {
    feed("{\"" W(REP) "\":\"" W(ACTION) "\",\"" W(ID) "\":\"110\"}\n");
}
static void auto_key(void) {
    feed("{\"" W(REP) "\":\"" W(ACTION) "\",\"" W(ID) "\":\"111\"}\n");
}
static void datetime(void) {
    feed("{\"" W(REP) "\":\"" W(DATETIME) "\",\"" W(YEAR) "\":\"2026\",\"" W(MONTH) "\":\"12\",\"" W(DAY) "\":\"23\",\"" W(HOUR) "\":\"12\",\"" W(MINUTE) "\":\"0\",\"" W(SECOND) "\":\"0\",\"" W(WEEKDAY) "\":\"1\"}\n");
}
static void disconnect(void) { feed("{\"" W(REP) "\":\"" W(DISCONNECT) "\"}\n"); }
static unsigned logs(void) {
    unsigned n=0; const char *p=tx;
    while ((p=strstr(p,"\"" W(LOGWRITE) "\""))!=NULL) { ++n; ++p; }
    return n;
}
static void full_precharge(void) {
    assert(precharging && !charging && !sinking);
    adc=4095; advance(100);
    assert(sinking && !precharging && !charging);
}
static void start_charge(void) {
    full_precharge();
    adc=0; advance(600); assert(charging && !sinking);
}
static int field_value(unsigned id,const char *value) {
    char buf[128];
    snprintf(buf,sizeof buf,"{\"" W(REQ) "\":\"" W(SETTEXT) "\",\"" W(ID) "\":\"%u\",\"" W(TEXT) "\":\"%s\"}",id,value);
    return strstr(tx,buf)!=NULL;
}
static int result(const char *value) { return field_value(2,value); }
static int bin(const char *value) { return field_value(3,value); }
int main(void) {
    assert(jrlc_bin_ohms(0)==0);
    assert(jrlc_bin_ohms(99)==0);
    assert(jrlc_bin_ohms(100)==100);
    assert(jrlc_bin_ohms(21638)==22000);
    assert(jrlc_bin_ohms(472340)==470000);
    assert(jrlc_bin_ohms(10150076)==10000000);
    assert(jrlc_bin_ohms(21000)==20000); /* tie goes lower */
    assert(jrlc_bin_ohms(9657)==10000);
    assert(jrlc_bin_ohms(9577)==10000);
    assert(jrlc_bin_ohms(20757425)==20000000);
    assert(jrlc_ohms(0)==0);
    assert(jrlc_ohms(826)==0);
    assert(jrlc_ohms(827)==0);
    assert(jrlc_ohms(8631)==9656);
    assert(jrlc_ohms(79872)==97803);
    assert(jrlc_ohms(0xffffff)==20757425);
    jrlc_setup(); jrlc_loop(); assert(strstr(tx,W(DATETIME)));
    clear(); datetime(); assert(strstr(tx,"jrlc - Resistance meter"));
    clear(); key(); assert(strstr(tx,"Warming up") && precharging && !sinking && result("--") && bin("--"));
    assert(logs()==2);
    adc=4080; advance(100); assert(precharging && starts==0);
    adc=4094; advance(100); assert(precharging && starts==0);
    adc=4095; advance(100); assert(sinking && !precharging);
    adc=20; advance(100); assert(!charging && starts==0);
    adc=1; advance(100); assert(!charging && starts==0);
    adc=0; advance(400); assert(charging && starts==1 && !sinking);
    capture=0; key(); assert(charging); capture=1;
    clear(); advance(1000);
    assert(!charging && sinking && logs()==0);
    adc=3; advance(100); assert(!charging && logs()==0);
    adc=0; advance(300);
    assert(strstr(tx,"1, 9656, 8631, 1078.875, 0, 400, 300, 600") && logs()==1);
    assert(!result("9656") && !bin("10 kOhm") && strstr(tx,"Measuring..."));
    raw=8632; start_charge(); assert(starts==2);
    advance(1000); assert(!charging && sinking);
    advance(400);
    assert(strstr(tx,"2, 9657, 8632") && result("9657") && bin("10 kOhm") && !result("9656"));
    assert(strstr(tx,"Complete") && logs()==2);
    assert(precharges==2 && sinking && !charging && !precharging);
    unsigned n=starts; advance(100000); assert(starts==n);
    clear(); key(); capture=0; start_charge();
    advance(2000000); assert(!charging && sinking && strstr(tx,"Charge timeout"));
    assert(strstr(tx,"1, ERROR") && logs()==3 && result("--") && bin("--"));
    clear(); key(); full_precharge(); adc=100; advance(4999900); assert(!strstr(tx,"Not discharged"));
    advance(100); assert(!charging && strstr(tx,"Not discharged"));
    assert(strstr(tx,"ADC: 100"));
    clear(); key(); adc=-1; advance(100); assert(strstr(tx,"Precharge ADC timeout") && sinking);
    clear(); key(); adc=4094; advance(4999900); assert(precharging && !strstr(tx,"Precharge not full"));
    advance(100); assert(strstr(tx,"Precharge not full") && strstr(tx,"ADC: 4094") && sinking);
    clear(); key(); full_precharge(); adc=-1; advance(100); assert(strstr(tx,"ADC timeout"));
    clear(); key(); capture=-1; start_charge(); advance(1000); assert(!charging && sinking && strstr(tx,"Charge timeout"));
    now=0xffffff80u; clear(); key(); capture=1; raw=8631; start_charge(); advance(1000);
    assert(!charging && sinking);
    advance(400); assert(strstr(tx,"8631") && strstr(tx,"0, 400, 100, 600"));
    assert(precharging);
    disconnect(); assert(!charging && sinking && !precharging);
    n=starts; advance(4000000); assert(starts==n);
    clear(); datetime(); assert(strstr(tx,"Ready - insert a resistor"));
    clear(); key(); start_charge(); disconnect(); assert(sinking && !charging);
    clear(); datetime();
    /* Actual measurement failure must not display the warm-up result. */
    clear(); key(); start_charge(); advance(1000); advance(400); capture=0;
    start_charge(); advance(2000000);
    assert(strstr(tx,"2, ERROR") && !result("9656") && result("--") && bin("--") && !charging && sinking);
    /* ADC refuses zero after capture: abort, leave sink enabled. */
    clear(); key(); capture=1; start_charge(); advance(1000);
    adc=1; advance(5000000); assert(strstr(tx,"Not discharged") && sinking && !charging);
    /* Human-readable bin labels and low range suppression. */
    clear(); key(); capture=1; raw=4625;
    start_charge(); advance(1000); advance(400);
    start_charge(); advance(1000); advance(400);
    assert(bin("4.7 kOhm"));
    clear(); key(); raw=833;
    start_charge(); advance(1000); advance(400);
    start_charge(); advance(1000); advance(400);
    assert(bin("-- (low range)"));
    /* Continuous mode starts immediately, repeats after its gap, holds
       the last result during new captures, retries open and stops safely. */
    clear(); auto_key(); assert(precharging && strstr(tx,"Stop Auto"));
    raw=8632; capture=1;
    start_charge(); advance(1000); advance(400);
    start_charge(); advance(1000); advance(400);
    assert(result("9657") && bin("10 kOhm") && strstr(tx,"Auto - result"));
    clear(); n=starts; advance(249999); assert(starts==n && sinking && !precharging);
    advance(1); assert(precharging && !result("--") && !bin("--"));
    capture=0; start_charge(); advance(2000000);
    assert(sinking && !charging && result("--") && bin("--") && strstr(tx,"Auto - open / out of range"));
    clear(); advance(250000); assert(precharging);
    capture=1; raw=4625;
    start_charge(); advance(1000); advance(400);
    start_charge(); advance(1000); advance(400);
    assert(bin("4.7 kOhm") && strstr(tx,"Auto - result"));
    clear(); advance(250000); assert(precharging);
    start_charge(); assert(charging);
    auto_key(); assert(sinking && !charging && !precharging && strstr(tx,"Auto stopped") && strstr(tx,"Start Auto"));
    assert(!result("--") && !bin("--")); /* preserve last completed value on stop */
    n=starts; advance(4000000); assert(starts==n);
    /* Manual still works after stop. Auto stops on non-open ADC failure. */
    clear(); key(); assert(precharging && result("--")); disconnect();
    clear(); datetime(); auto_key(); assert(precharging);
    adc=-1; advance(100); assert(sinking && strstr(tx,"Precharge ADC timeout") && strstr(tx,"Start Auto"));
    n=starts; advance(300000); assert(starts==n && !precharging);
    /* Disconnect cancels automatic retry and returns to manual. */
    clear(); auto_key(); assert(precharging);
    disconnect(); assert(sinking && !charging && !precharging);
    clear(); datetime(); n=starts; advance(300000); assert(starts==n && !precharging);
    puts("jrlc: manual/auto, open retry, stop, fault/reconnect, calibrated result and E24 bin passed");
}
