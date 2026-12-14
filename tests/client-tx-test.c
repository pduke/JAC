/* JAC - JSON Automation Console
 * File: client-tx-test.c
 * Description: Host test of portable streaming transmitter.
 * Author: Paul Duke
 * Created: 2026-12-04
 * SPDX-License-Identifier: MIT
 */
#include "jac-client.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static char wire[1024]; static size_t used; static int fail;
int jac_write(uint8_t c) { if(fail) return -1; assert(used+1<sizeof wire); wire[used++]=(char)c; wire[used]=0; return 0; }
static void expect_bytes(const char *s, size_t len) { assert(used==len && memcmp(wire,s,len)==0); puts("PASS"); used=0; wire[0]=0; }
static void expect(const char *s) { expect_bytes(s,strlen(s)); }
int main(void) {
    assert(!jac_blank()); expect("{\"REQ\":\"BLANK\""); assert(!jac_send()); expect("}\n");
    assert(!jac_addtext(0,"Title")); assert(!jac_size(JAC_LARGE)); assert(!jac_send()); expect("{\"REQ\":\"ADDTEXT\",\"TEXT\":\"Title\",\"SIZE\":\"LARGE\"}\n");
    assert(!jac_addbutton(65535,"A\"B\\C\n\t\r\001")); assert(!jac_weight(2)); assert(!jac_valign(JAC_TOP)); assert(!jac_send()); expect("{\"REQ\":\"ADDBUTTON\",\"ID\":\"65535\",\"TEXT\":\"A\\\"B\\\\C\\u000A\\u0009\\u000D\\u0001\",\"WEIGHT\":\"2\",\"VALIGN\":\"TOP\"}\n");
    assert(!jac_settext(1,"72.5 \xC2\xB0")); assert(!jac_send()); expect("{\"REQ\":\"SETTEXT\",\"ID\":\"1\",\"TEXT\":\"72.5 \xC2\xB0\"}\n");
    assert(!jac_newline()); assert(!jac_weight(0)); assert(!jac_send()); expect("{\"REQ\":\"NEWLINE\",\"WEIGHT\":\"0\"}\n");
    assert(!jac_datetime()); assert(!jac_timezone("America/Chicago")); assert(!jac_send()); expect("{\"REQ\":\"DATETIME\",\"TIMEZONE\":\"America/Chicago\"}\n");
    assert(jac_send()<0 && jac_weight(1)<0 && jac_settext(0,"x")<0 && jac_addtext(1,0)<0); expect("");
    assert(!jac_blank()); assert(jac_datetime()<0); assert(!jac_abort()); expect_bytes("{\"REQ\":\"BLANK\"\000\n",sizeof("{\"REQ\":\"BLANK\"\000\n")-1);
    assert(!jac_blank()); fail=1; assert(jac_send()<0); assert(jac_datetime()<0); fail=0; assert(!jac_abort()); expect_bytes("{\"REQ\":\"BLANK\"\000\n",sizeof("{\"REQ\":\"BLANK\"\000\n")-1);
    assert(!jac_datetime()); assert(!jac_send()); expect("{\"REQ\":\"DATETIME\"}\n");
    assert(!jac_addspace()); assert(!jac_send()); expect("{\"REQ\":\"ADDSPACE\"}\n");
    assert(!jac_addline()); assert(!jac_send()); expect("{\"REQ\":\"ADDLINE\"}\n");
    assert(!jac_getconsole()); assert(!jac_send()); expect("{\"REQ\":\"GETCONSOLE\"}\n");
    assert(!jac_getswitch(42)); assert(!jac_send()); expect("{\"REQ\":\"GETSWITCH\",\"ID\":\"42\"}\n");
    assert(!jac_getcheck(42)); assert(!jac_send()); expect("{\"REQ\":\"GETCHECK\",\"ID\":\"42\"}\n");
    assert(!jac_getbutton(42)); assert(!jac_send()); expect("{\"REQ\":\"GETBUTTON\",\"ID\":\"42\"}\n");
    assert(!jac_getedit(42)); assert(!jac_send()); expect("{\"REQ\":\"GETEDIT\",\"ID\":\"42\"}\n");
    assert(!jac_addseek(42)); assert(!jac_send()); expect("{\"REQ\":\"ADDSEEK\",\"ID\":\"42\"}\n");
    assert(!jac_getseek(42)); assert(!jac_send()); expect("{\"REQ\":\"GETSEEK\",\"ID\":\"42\"}\n");
    assert(!jac_getcolor(42)); assert(!jac_send()); expect("{\"REQ\":\"GETCOLOR\",\"ID\":\"42\"}\n");
    assert(!jac_radiogroup(42)); assert(!jac_send()); expect("{\"REQ\":\"RADIOGROUP\",\"ID\":\"42\"}\n");
    assert(!jac_getradiogroup(42)); assert(!jac_send()); expect("{\"REQ\":\"GETRADIOGROUP\",\"ID\":\"42\"}\n");
    assert(!jac_addlist(42)); assert(!jac_send()); expect("{\"REQ\":\"ADDLIST\",\"ID\":\"42\"}\n");
    assert(!jac_getlist(42)); assert(!jac_send()); expect("{\"REQ\":\"GETLIST\",\"ID\":\"42\"}\n");
    assert(!jac_getlisttext(42)); assert(!jac_send()); expect("{\"REQ\":\"GETLISTTEXT\",\"ID\":\"42\"}\n");
    assert(!jac_listtimezones(42)); assert(!jac_send()); expect("{\"REQ\":\"LISTTIMEZONES\",\"ID\":\"42\"}\n");
    assert(!jac_addswitch(42, "Test")); assert(!jac_send()); expect("{\"REQ\":\"ADDSWITCH\",\"ID\":\"42\",\"TEXT\":\"Test\"}\n");
    assert(!jac_addcheck(42, "Test")); assert(!jac_send()); expect("{\"REQ\":\"ADDCHECK\",\"ID\":\"42\",\"TEXT\":\"Test\"}\n");
    assert(!jac_setbutton(42, "Test")); assert(!jac_send()); expect("{\"REQ\":\"SETBUTTON\",\"ID\":\"42\",\"TEXT\":\"Test\"}\n");
    assert(!jac_addedit(42, "Test")); assert(!jac_send()); expect("{\"REQ\":\"ADDEDIT\",\"ID\":\"42\",\"TEXT\":\"Test\"}\n");
    assert(!jac_setedit(42, "Test")); assert(!jac_send()); expect("{\"REQ\":\"SETEDIT\",\"ID\":\"42\",\"TEXT\":\"Test\"}\n");
    assert(!jac_addradiobutton(42, "Test")); assert(!jac_send()); expect("{\"REQ\":\"ADDRADIOBUTTON\",\"ID\":\"42\",\"TEXT\":\"Test\"}\n");
    assert(!jac_addlistitem(42, "Test")); assert(!jac_send()); expect("{\"REQ\":\"ADDLISTITEM\",\"ID\":\"42\",\"TEXT\":\"Test\"}\n");
    assert(!jac_setswitch(42, "ON")); assert(!jac_send()); expect("{\"REQ\":\"SETSWITCH\",\"ID\":\"42\",\"STATE\":\"ON\"}\n");
    assert(!jac_setcheck(42, "ON")); assert(!jac_send()); expect("{\"REQ\":\"SETCHECK\",\"ID\":\"42\",\"STATE\":\"ON\"}\n");
    assert(!jac_setseek(42, -123456)); assert(!jac_send()); expect("{\"REQ\":\"SETSEEK\",\"ID\":\"42\",\"LEVEL\":\"-123456\"}\n");
    assert(!jac_addcolor(42)); assert(!jac_send()); expect("{\"REQ\":\"ADDCOLOR\",\"ID\":\"42\"}\n");
    assert(!jac_setcolor(42, "ABCDEF")); assert(!jac_send()); expect("{\"REQ\":\"SETCOLOR\",\"ID\":\"42\",\"COLOR\":\"ABCDEF\"}\n");
    assert(!jac_addcolordisplay(42)); assert(!jac_send()); expect("{\"REQ\":\"ADDCOLORDISPLAY\",\"ID\":\"42\"}\n");
    assert(!jac_setcolordisplay(42, "ABCDEF")); assert(!jac_send()); expect("{\"REQ\":\"SETCOLORDISPLAY\",\"ID\":\"42\",\"COLOR\":\"ABCDEF\"}\n");
    assert(!jac_setradiogroup(42, 0)); assert(!jac_send()); expect("{\"REQ\":\"SETRADIOGROUP\",\"ID\":\"42\",\"SELECTED\":\"\"}\n");
    assert(!jac_setlist(42, 3)); assert(!jac_send()); expect("{\"REQ\":\"SETLIST\",\"ID\":\"42\",\"INDEX\":\"3\"}\n");
    assert(!jac_toast("Test")); assert(!jac_send()); expect("{\"REQ\":\"TOAST\",\"TEXT\":\"Test\"}\n");
    assert(!jac_setmode("APPLICATION")); assert(!jac_send()); expect("{\"REQ\":\"SETMODE\",\"MODE\":\"APPLICATION\"}\n");
    assert(!jac_addseek(1)); assert(!jac_min(-2147483647)); assert(!jac_max(2147483647)); assert(!jac_level(-5)); assert(!jac_live("OFF")); assert(!jac_rate(20)); assert(!jac_send()); expect("{\"REQ\":\"ADDSEEK\",\"ID\":\"1\",\"MIN\":\"-2147483647\",\"MAX\":\"2147483647\",\"LEVEL\":\"-5\",\"LIVE\":\"OFF\",\"RATE\":\"20\"}\n");
    assert(!jac_addedit(2,"")); assert(!jac_type(JAC_PASSWORD)); assert(!jac_length(12)); assert(!jac_log(JAC_NO)); assert(!jac_gravity(JAC_RIGHT)); assert(!jac_send()); expect("{\"REQ\":\"ADDEDIT\",\"ID\":\"2\",\"TEXT\":\"\",\"TYPE\":\"PASSWORD\",\"LENGTH\":\"12\",\"LOG\":\"NO\",\"GRAVITY\":\"RIGHT\"}\n");
    assert(!jac_addspace()); assert(!jac_height("SMALL")); assert(!jac_send()); expect("{\"REQ\":\"ADDSPACE\",\"HEIGHT\":\"SMALL\"}\n");
    assert(!jac_addcolordisplay(0)); assert(!jac_color("ABCDEF")); assert(!jac_shape("BOX")); assert(!jac_send()); expect("{\"REQ\":\"ADDCOLORDISPLAY\",\"COLOR\":\"ABCDEF\",\"SHAPE\":\"BOX\"}\n");
    assert(!jac_radiogroup(1)); assert(!jac_orientation("VERTICAL")); assert(!jac_send()); expect("{\"REQ\":\"RADIOGROUP\",\"ID\":\"1\",\"ORIENTATION\":\"VERTICAL\"}\n");
    assert(!jac_addswitch(2,"Motor")); assert(!jac_state(JAC_ON)); assert(!jac_send()); expect("{\"REQ\":\"ADDSWITCH\",\"ID\":\"2\",\"TEXT\":\"Motor\",\"STATE\":\"ON\"}\n");
    assert(!jac_toast("OK")); assert(!jac_duration(60000)); assert(!jac_send()); expect("{\"REQ\":\"TOAST\",\"TEXT\":\"OK\",\"DURATION\":\"60000\"}\n");
    assert(!jac_setmode("APPLICATION")); assert(!jac_title("Test")); assert(!jac_send()); expect("{\"REQ\":\"SETMODE\",\"MODE\":\"APPLICATION\",\"TITLE\":\"Test\"}\n");
    assert(!jac_setmode(NULL)); assert(!jac_title("BM328")); assert(!jac_send()); expect("{\"REQ\":\"SETMODE\",\"TITLE\":\"BM328\"}\n");
    assert(jac_setseek(1,INT32_MIN)<0); assert(jac_addswitch(0,"bad")<0); expect("");
    assert(!jac_addbutton(5,"AC")); assert(!jac_fgcolor("FFFFFF")); assert(!jac_bgcolor("aa3333")); assert(!jac_send()); expect("{\"REQ\":\"ADDBUTTON\",\"ID\":\"5\",\"TEXT\":\"AC\",\"FGCOLOR\":\"FFFFFF\",\"BGCOLOR\":\"aa3333\"}\n");
    assert(!jac_addtext(0,"Title")); assert(!jac_bgcolor("000000")); assert(!jac_send()); expect("{\"REQ\":\"ADDTEXT\",\"TEXT\":\"Title\",\"BGCOLOR\":\"000000\"}\n");
    assert(!jac_setstyle(5)); assert(!jac_fgcolor(JAC_DEFAULT)); assert(!jac_send()); expect("{\"REQ\":\"SETSTYLE\",\"ID\":\"5\",\"FGCOLOR\":\"DEFAULT\"}\n");
    assert(!jac_setstyle(5)); assert(!jac_bordercolor("123abc")); assert(!jac_send()); expect("{\"REQ\":\"SETSTYLE\",\"ID\":\"5\",\"BORDERCOLOR\":\"123abc\"}\n");
    assert(!jac_setstyle(5)); assert(!jac_bordercolor(JAC_DEFAULT)); assert(!jac_send()); expect("{\"REQ\":\"SETSTYLE\",\"ID\":\"5\",\"BORDERCOLOR\":\"DEFAULT\"}\n");
    assert(jac_setstyle(0)<0 && jac_fgcolor("FFFFFF")<0); expect("");
    puts("All streaming TX tests passed."); return 0;
}
