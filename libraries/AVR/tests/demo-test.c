/* JAC - JSON Automation Console
 * File: demo-test.c
 * Description: Native demo with host mock transport and timer.
 * Author: Paul Duke
 * Created: 2026-12-04
 * SPDX-License-Identifier: MIT
 */
#include <assert.h>
#include <stdio.h>
#define main firmware_main
#include "../examples/LibrarySmokeTest/main.c"
#undef main
volatile uint8_t DDRB,PORTB,TCCR0A,TCCR0B,TCNT0,OCR0A,TIFR0,TIMSK0;
static char tx[4096]; static size_t used;
static const char *rx="";
void jac_uart_init(void) {}
int jac_write(uint8_t ch) { assert(used+1<sizeof tx); tx[used++]=(char)ch; tx[used]=0; return 0; }
int jac_read(void) { return *rx ? (unsigned char)*rx++ : -1; }
static void clear(void) { used=0; tx[0]=0; }
static void advance(unsigned n) { while(n--) TIMER0_COMPA_vect(); }
int main(void) {
    setup();
#if F_CPU == 16000000UL
    assert(OCR0A == 249 && TCCR0B == (_BV(CS01) | _BV(CS00)));
#elif F_CPU == 18432000UL
    assert(OCR0A == 71 && TCCR0B == _BV(CS02));
#endif
    loop(); assert(!strcmp(tx,"{\"REQ\":\"DATETIME\"}\n")); clear();
    advance(999); loop(); assert(!used); advance(1); loop(); assert(strstr(tx,"DATETIME")); clear();
    rx="{\"REP\":\"DATETIME\",\"YEAR\":\"2026\",\"MONTH\":\"12\",\"DAY\":\"4\",\"HOUR\":\"7\",\"MINUTE\":\"0\",\"SECOND\":\"0\",\"WEEKDAY\":\"5\"}\n";
    loop(); assert(strstr(tx,"\"REQ\":\"BLANK\"")); assert(strstr(tx,"\"REQ\":\"ADDSWITCH\"")); assert(strstr(tx,"\"GRAVITY\":\"CENTER\"")); clear();
    rx="{\"REP\":\"DISCONNECT\"}\n{\"REP\":\"CONNECT\"}\n"; loop(); assert(!strcmp(tx,"{\"REQ\":\"DATETIME\"}\n")); clear();
    rx="{\"REP\":\"DATETIME\",\"YEAR\":\"2026\",\"MONTH\":\"12\",\"DAY\":\"4\",\"HOUR\":\"7\",\"MINUTE\":\"0\",\"SECOND\":\"0\",\"WEEKDAY\":\"5\"}\n";
    loop(); assert(strstr(tx,"\"REQ\":\"BLANK\"")); clear();
    advance(1000); loop(); assert(strstr(tx,"\"TEXT\":\"1\"")); clear();
    rx="{\"REP\":\"ACTION\",\"ID\":\"2\"}\n{\"REP\":\"ACTION\",\"ID\":\"3\",\"STATE\":\"ON\"}\n";
    loop(); assert(strstr(tx,"\"TEXT\":\"0\"")); assert(PORTB&_BV(PB5));
    rx="{\"REP\":\"ACTION\",\"ID\":\"3\",\"STATE\":\"OFF\"}\n"; loop(); assert(!(PORTB&_BV(PB5)));
    puts("Native demo host simulation passed");
}
