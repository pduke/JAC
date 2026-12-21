/* JAC - JSON Automation Console | Paul Duke | MIT
 * Exercise the same compact wire representation in native and AVR-shim builds.
 */
#include "jac-client.h"
#include "jac-client-keywords.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#if !defined(JAC_CLIENT_COMPACT) || !JAC_CLIENT_COMPACT
#error Build this test with JAC_CLIENT_COMPACT=1
#endif
#ifdef __AVR__
#define CALL(name) name##_P
#define TEXT(s) PSTR(s)
#else
#define CALL(name) name
#define TEXT(s) (s)
#endif
static char output[1024];
static size_t used;
static const unsigned char *input;
static unsigned events, last_action, last_field, last_id, errors;
static char last_value[JAC_RX_SIZE];
static unsigned date_fields, console_fields;
int jac_write(uint8_t ch) {
    assert(used+1<sizeof output); output[used++]=(char)ch; output[used]=0;
    return 0;
}
int jac_read(void) { return *input ? *input++ : -1; }
void jac_receive(uint8_t action,uint16_t id,uint8_t field,const char *value) {
    ++events; last_action=action; last_field=field; last_id=id;
    if(value) { assert(strlen(value)<sizeof last_value); strcpy(last_value,value); }
    else last_value[0]=0;
    if(action==JAC_ERROR) ++errors;
    if(action==JAC_DATETIME && field!=JAC_END) ++date_fields;
    if(action==JAC_GETCONSOLE && field!=JAC_END) {
        ++console_fields;
        if(field==JAC_PLATFORM) assert(jac_value_is(value,JAC_LINUX));
    }
}
static void expect(const char *s) {
    assert(!strcmp(output,s)); used=0; output[0]=0;
}
static void feed(const char *s) { input=(const unsigned char*)s; jac_poll(); }
int main(void) {
    assert(!CALL(jac_logwrite)(TEXT("A\nB\t")) && !jac_send()); expect("{\"RQ\":\"LW\",\"TX\":\"A\\u000AB\\u0009\"}\n");
    assert(!jac_blank() && !jac_send()); expect("{\"RQ\":\"AO\"}\n");
    assert(!jac_datetime() && !jac_send()); expect("{\"RQ\":\"DT\"}\n");
    assert(!CALL(jac_addbutton)(12,TEXT("RQ FL π")));
    assert(!CALL(jac_size)(JAC_LARGE) && !CALL(jac_valign)(JAC_FILL));
    assert(!CALL(jac_fgcolor)(TEXT("FFFFFF")) && !CALL(jac_bgcolor)(TEXT("101B13")) && !jac_send());
    expect("{\"RQ\":\"AB\",\"ID\":\"12\",\"TX\":\"RQ FL π\",\"SZ\":\"LG\",\"VA\":\"FL\",\"FG\":\"FFFFFF\",\"BG\":\"101B13\"}\n");
    assert(!jac_setstyle(12) && !CALL(jac_bordercolor)(JAC_DEFAULT) && !jac_send());
    expect("{\"RQ\":\"SS\",\"ID\":\"12\",\"BC\":\"DF\"}\n");
    assert(!CALL(jac_settitle)(TEXT("MO")) && !jac_send());
    expect("{\"RQ\":\"TT\",\"TI\":\"MO\"}\n");
    assert(!CALL(jac_setswitch)(42,JAC_OFF) && !jac_send());
    expect("{\"RQ\":\"CQ\",\"ID\":\"42\",\"SA\":\"OF\"}\n");
    assert(!jac_addspace() && !CALL(jac_height)(JAC_SMALL) && !jac_send());
    expect("{\"RQ\":\"AS\",\"HT\":\"SM\"}\n");
    assert(!CALL(jac_settitle)(TEXT("BM168")) && !jac_send());
    expect("{\"RQ\":\"TT\",\"TI\":\"BM168\"}\n");
    feed("{\"RP\":\"CN\"}\n"); assert(last_action==JAC_CONNECT && last_field==JAC_END);
    feed("{\"RP\":\"DT\",\"DH\":\"2026\",\"CA\":\"12\",\"AW\":\"15\",\"BN\":\"10\",\"BY\":\"11\",\"CG\":\"5\",\"DD\":\"2\"}\n");
    assert(date_fields==7 && last_action==JAC_DATETIME && last_field==JAC_END);
    feed("{\"RP\":\"AC\",\"ID\":\"12\"}\n");
    assert(last_action==JAC_ACTION && last_field==JAC_END && last_id==12);
    feed("{\"RP\":\"AC\",\"ID\":\"42\",\"SA\":\"OF\"}\n");
    assert(last_action==JAC_ACTION && last_field==JAC_STATE && jac_value_is(last_value,JAC_OFF));
    feed("{\"RP\":\"AC\",\"ID\":\"42\",\"TX\":\"OF\"}\n");
    assert(last_action==JAC_ACTION && last_field==JAC_TEXT && !strcmp(last_value,"OF"));
    feed("{\"RP\":\"BE\",\"CC\":\"LX\",\"DA\":\"1.0\",\"DE\":\"640\",\"HT\":\"480\"}\n");
    assert(console_fields==4 && last_action==JAC_GETCONSOLE && last_field==JAC_END);
    feed("{\"RP\":\"DC\"}\n"); assert(last_action==JAC_DISCONNECT && last_field==JAC_END);
    assert(!errors && events==18);
    feed("{\"REP\":\"CONNECT\"}\n"); assert(errors==1 && last_action==JAC_ERROR);
    puts("Compact client TX/RX, handshake, literal text and shared values passed");
    return 0;
}
