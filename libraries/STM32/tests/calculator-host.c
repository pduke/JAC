/* JAC - Paul Duke - MIT. STM32 calculator foreground host integration. */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "jac-client.h"
#include "jac-client-keywords.h"
#include "calculator.h"
#include "platform.h"
#define W(k) JAC_WIRE_WORD(k)
static char tx[32768];
static size_t used;
static const char *rx="";
static uint32_t ticks;
void platform_init(void) {}
uint32_t platform_ticks(void) { return ticks+=PLATFORM_TICK_HZ/1000000u; }
int jac_read(void) { return *rx?(unsigned char)*rx++:-1; }
int jac_write(uint8_t c) { assert(used+1<sizeof tx); tx[used++]=(char)c; tx[used]=0; return 0; }
static void clear(void) { used=0; tx[0]=0; }
static void feed(const char *s) { rx=s; calculator_loop(); assert(!*rx); rx=""; }
static void key(unsigned k) {
    char msg[80];
    snprintf(msg,sizeof msg,"{\"" W(REP) "\":\"" W(ACTION) "\",\"ID\":\"%u\"}\n",100u+k);
    feed(msg);
}
static void datetime(void) {
    feed("{\"" W(REP) "\":\"" W(DATETIME) "\",\"" W(YEAR) "\":\"2026\",\"" W(MONTH) "\":\"12\",\"" W(DAY) "\":\"21\",\"" W(HOUR) "\":\"12\",\"" W(MINUTE) "\":\"0\",\"" W(SECOND) "\":\"0\",\"" W(WEEKDAY) "\":\"1\"}\n");
}
int main(void) {
    calculator_setup(); calculator_loop();
    assert(strstr(tx,W(DATETIME))); clear(); datetime();
    assert(strstr(tx,PLATFORM_NAME " Scientific Calculator"));
    char info[64];
    snprintf(info,sizeof info,"%lu MHz | UART %lu baud",(unsigned long)(F_CPU/1000000UL),(unsigned long)BAUD);
    assert(strstr(tx,info));
    clear(); key(2); key(K_ADD); key(3); key(K_EQ);
    assert(strstr(tx,"\"" W(ID) "\":\"1\",\"" W(TEXT) "\":\"5\""));
    clear(); key(K_INFO);
    assert(strstr(tx,"64 / 15") && strstr(tx,"Hardware FP32 | Software FP64"));
    assert(strstr(tx,PLATFORM_MEMORY) && strstr(tx,PLATFORM_TIMER));
    clear(); key(K_INFO); key(K_INFO+1);
    assert(strstr(tx,"Easy as π")); clear(); key(K_INFO+2);
    assert(strstr(tx,"3.1415926535") && strstr(tx,"1.000")); clear(); key(K_INFO+3);
    assert(strstr(tx,"3.1415926535897932384626433")); clear(); key(K_INFO+4);
    assert(strstr(tx,"3.14159265358979323846264338327950288419716939937510"));
    clear(); feed("{\"" W(REP) "\":\"" W(DISCONNECT) "\"}\n");
    feed("{\"" W(REP) "\":\"" W(CONNECT) "\"}\n");
    assert(strstr(tx,W(DATETIME))); clear(); datetime();
    assert(strstr(tx,"Easy as π")); clear(); key(K_INFO+1);
    assert(strstr(tx,PLATFORM_NAME " Scientific Calculator") && strstr(tx,"\"" W(ID) "\":\"1\",\"" W(TEXT) "\":\"5\""));
    puts("STM32 calculator handshake, arithmetic, info, pi and reconnect passed");
    return 0;
}
