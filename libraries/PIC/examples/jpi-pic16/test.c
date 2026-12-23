/* JAC - Paul Duke - MIT. Standalone PIC16 pi integration test. */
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
static uint32_t ticks;
void platform_init(void) {}
uint32_t platform_ticks(void) { return ticks+=70001u; }
int jac_read(void) { return *rx?(unsigned char)*rx++:-1; }
int jac_write(uint8_t c) { assert(used+1<sizeof tx); tx[used++]=(char)c; tx[used]=0; return 0; }
static void clear(void) { used=0; tx[0]=0; }
static void feed(const char *s) { rx=s; jpi_loop(); assert(!*rx); rx=""; }
static void key(unsigned k) {
    char msg[80];
    snprintf(msg,sizeof msg,"{\"" W(REP) "\":\"" W(ACTION) "\",\"" W(ID) "\":\"%u\"}\n",k);
    feed(msg);
}
static void datetime(void) {
    feed("{\"" W(REP) "\":\"" W(DATETIME) "\",\"" W(YEAR) "\":\"2026\",\"" W(MONTH) "\":\"12\",\"" W(DAY) "\":\"23\",\"" W(HOUR) "\":\"12\",\"" W(MINUTE) "\":\"0\",\"" W(SECOND) "\":\"0\",\"" W(WEEKDAY) "\":\"1\"}\n");
}
int main(void) {
    jpi_setup(); jpi_loop(); assert(strstr(tx,W(DATETIME)));
    clear(); datetime(); assert(strstr(tx,"Easy as π") && strstr(tx,"382 bytes"));
    clear(); key(110); assert(strstr(tx,"3.1415926535") && strstr(tx,"70001.000"));
    clear(); key(125); assert(strstr(tx,"3.1415926535897932384626433") && strstr(tx,"70001.000"));
    clear(); ticks=0xfffd0000u; key(150);
    assert(strstr(tx,"3.14159265358979323846264338327950288419716939937510") && strstr(tx,"70001.000"));
    clear(); key(100); assert(!used);
    feed("{\"" W(REP) "\":\"" W(DISCONNECT) "\"}\n");
    feed("{\"" W(REP) "\":\"" W(CONNECT) "\"}\n"); assert(strstr(tx,W(DATETIME)));
    clear(); datetime(); assert(strstr(tx,"Easy as π") && strstr(tx,"3.14159265358979323846264338327950288419716939937510"));
    puts("PIC16 pi: handshake, 10/25/50 digits, integer timing, timer wrap and reconnect passed");
}
