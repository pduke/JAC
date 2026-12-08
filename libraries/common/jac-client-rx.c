/* JAC - JSON Automation Console
 * File: jac-client-rx.c
 * Description: Allocation-free flat JSON reply parser.
 * Author: Paul Duke
 * Created: 2026-12-04
 * SPDX-License-Identifier: MIT
 */
#include "jac-client.h"
#include "jac-client-strings.h"
#include <stddef.h>
#ifdef __AVR__
#include <avr/pgmspace.h>
#define EQ(s) (strcmp_P(buf,jac_wire_##s)==0)
#else
#define EQ(s) (strcmp(buf,jac_wire_##s)==0)
#endif
#include <string.h>
#if JAC_RX_SIZE < 12 || JAC_RX_SIZE > 65535
#error JAC_RX_SIZE must be 12..65535
#endif
enum { START, KEY_FIRST, KEY_NEXT, KEY_STRING, COLON, VALUE_START,
       VALUE_STRING, AFTER, CLOSED, BAD };
enum { K_REP=250, K_ID=251 };
static char buf[JAC_RX_SIZE];
static uint16_t used, id, seen, unicode, high;
static uint8_t state, action, key, pending, escape, digits, utfleft;
static uint8_t utfmin, utfmax;
void jac_reset_rx(void) {
    used=id=seen=unicode=high=0;
    state=START; action=key=pending=escape=digits=utfleft=0;
    utfmin=0x80; utfmax=0xbf;
}
static void fail(void) { state=BAD; }
static void append(uint8_t c) {
    if (used>=JAC_RX_SIZE-1 || !c) { fail(); return; }
    buf[used++]=(char)c;
}
static void codepoint(uint32_t c) {
    if(c<0x80) append((uint8_t)c);
    else if(c<0x800) { append(0xc0|(c>>6)); append(0x80|(c&63)); }
    else if(c<0x10000) { append(0xe0|(c>>12)); append(0x80|((c>>6)&63)); append(0x80|(c&63)); }
    else { append(0xf0|(c>>18)); append(0x80|((c>>12)&63)); append(0x80|((c>>6)&63)); append(0x80|(c&63)); }
}
static uint8_t field(void) {
    if(EQ(REP)) return K_REP;
    if(EQ(ID)) return K_ID;
#define FIELD(s) if(EQ(s)) return JAC_##s
    FIELD(STATE); FIELD(TEXT); FIELD(LEVEL); FIELD(COLOR); FIELD(SELECTED); FIELD(INDEX);
    FIELD(YEAR); FIELD(MONTH); FIELD(DAY); FIELD(HOUR); FIELD(MINUTE); FIELD(SECOND); FIELD(WEEKDAY);
    FIELD(PLATFORM); FIELD(VERSION); FIELD(WIDTH); FIELD(HEIGHT);
#undef FIELD
    return 0;
}
static void value(void) {
    if(key==K_REP) {
        if(action) { fail(); return; }
        if(EQ(ACTION)) action=JAC_ACTION;
        else if(EQ(DATETIME)) action=JAC_DATETIME;
        else if(EQ(GETCONSOLE)) action=JAC_GETCONSOLE;
        else if(EQ(CONNECT)) action=JAC_CONNECT;
        else if(EQ(DISCONNECT)) action=JAC_DISCONNECT;
        else fail();
    } else if(key==K_ID) {
        uint32_t n=0; uint16_t i;
        if(action!=JAC_ACTION || id || !used) { fail(); return; }
        for(i=0;i<used;i++) { if(buf[i]<'0'||buf[i]>'9') { fail(); return; } n=n*10+(buf[i]-'0'); if(n>65535) { fail(); return; } }
        if(!n) { fail(); return; } id=(uint16_t)n;
    } else if(action==JAC_ACTION) {
        if(!id || pending || key<JAC_STATE || key>JAC_INDEX) { fail(); return; }
        pending=key;
    } else {
        if(action!=JAC_DATETIME && action!=JAC_GETCONSOLE) { fail(); return; }
        uint8_t first=action==JAC_DATETIME?JAC_YEAR:JAC_PLATFORM;
        uint8_t last=action==JAC_DATETIME?JAC_WEEKDAY:JAC_HEIGHT;
        uint16_t bit;
        if(!action || key<first || key>last) { fail(); return; }
        bit=(uint16_t)1<<(key-first);
        if(seen&bit) { fail(); return; }
        seen|=bit; jac_receive(action,0,key,buf);
    }
}
static void string_end(void) {
    if(high || utfleft) { fail(); return; }
    buf[used]=0;
    if(state==KEY_STRING) {
        key=field();
        if(!key || (!action && key!=K_REP) || (action==JAC_ACTION && pending)) { fail(); return; }
        state=COLON;
    } else { state=AFTER; value(); }
}
static void string_byte(uint8_t c) {
    if(digits) {
        uint8_t h;
        if(c>='0'&&c<='9') h=c-'0'; else if(c>='a'&&c<='f') h=c-'a'+10;
        else if(c>='A'&&c<='F') h=c-'A'+10; else { fail(); return; }
        unicode=(uint16_t)((unicode<<4)|h);
        if(--digits==0) {
            if(high) {
                if(unicode<0xdc00||unicode>0xdfff) { fail(); return; }
                codepoint(0x10000UL+(((uint32_t)high-0xd800)<<10)+(unicode-0xdc00)); high=0;
            } else if(unicode>=0xd800&&unicode<=0xdbff) high=unicode;
            else if(unicode>=0xdc00&&unicode<=0xdfff) fail();
            else codepoint(unicode);
        }
        return;
    }
    if(escape) {
        escape=0;
        if(c=='u') { digits=4; unicode=0; return; }
        if(high) { fail(); return; }
        switch(c) { case '"': case '\\': case '/': append(c); break;
        case 'b': append(8); break; case 'f': append(12); break; case 'n': append(10); break;
        case 'r': append(13); break; case 't': append(9); break; default: fail(); }
        return;
    }
    if(utfleft) {
        if(c<utfmin || c>utfmax) { fail(); return; }
        --utfleft; utfmin=0x80; utfmax=0xbf; append(c); return;
    }
    if(c=='\\') { escape=1; return; }
    if(high) { fail(); return; }
    if(c=='"') { string_end(); return; }
    if(c<32) { fail(); return; }
    if(c>=0x80) {
        utfmin=0x80; utfmax=0xbf;
        if(c>=0xc2&&c<=0xdf) utfleft=1;
        else if(c>=0xe0&&c<=0xef) { utfleft=2; if(c==0xe0) utfmin=0xa0; if(c==0xed) utfmax=0x9f; }
        else if(c>=0xf0&&c<=0xf4) { utfleft=3; if(c==0xf0) utfmin=0x90; if(c==0xf4) utfmax=0x8f; }
        else { fail(); return; }
    }
    append(c);
}
static void byte(uint8_t c) {
    if(c=='\n') {
        if(state==START) return;
        if(state==CLOSED && ((action==JAC_ACTION && id) || (action==JAC_DATETIME && seen==127) || (action==JAC_GETCONSOLE && seen==15) || action==JAC_CONNECT || action==JAC_DISCONNECT)) {
            jac_receive(action,id,pending,pending?buf:NULL);
        } else jac_receive(JAC_ERROR,id,JAC_END,NULL);
        jac_reset_rx(); return;
    }
    if(state==BAD) return;
    if(state==KEY_STRING || state==VALUE_STRING) { string_byte(c); return; }
    if(c==' '||c=='\t'||c=='\r') return;
    switch(state) {
    case START: if(c=='{') state=KEY_FIRST; else fail(); break;
    case KEY_FIRST: case KEY_NEXT: if(c=='"') { used=0; state=KEY_STRING; } else fail(); break;
    case COLON: if(c==':') state=VALUE_START; else fail(); break;
    case VALUE_START: if(c=='"') { used=0; state=VALUE_STRING; } else fail(); break;
    case AFTER: if(c=='}') state=CLOSED; else if(c==',' && !pending) state=KEY_NEXT; else fail(); break;
    default: fail(); break;
    }
}
void jac_poll(void) { int c; while((c=jac_read())>=0) byte((uint8_t)c); }
