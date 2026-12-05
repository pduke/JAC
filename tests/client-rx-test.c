/* JAC - JSON Automation Console
 * File: client-rx-test.c
 * Description: Host tests of streaming reply parser.
 * Author: Paul Duke
 * Created: 2026-12-04
 * SPDX-License-Identifier: MIT
 */
#include "jac-client.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static const unsigned char *input;
static size_t remaining;
static struct { uint8_t action,field; uint16_t id; char value[JAC_RX_SIZE]; int null; } events[16];
static unsigned count, tests;
int jac_read(void) { if(!remaining) return -1; --remaining; return *input++; }
void jac_receive(uint8_t a,uint16_t id,uint8_t f,const char *v) {
    assert(count<16); events[count].action=a; events[count].id=id; events[count].field=f;
    events[count].null=!v; if(v) strcpy(events[count].value,v); ++count;
}
static void feed(const char *s) { input=(const unsigned char*)s; remaining=strlen(s); jac_poll(); assert(!remaining); }
static void check(unsigned i,uint8_t a,uint16_t id,uint8_t f,const char *v) {
    assert(i<count && events[i].action==a && events[i].id==id && events[i].field==f);
    assert(v ? !events[i].null && !strcmp(v,events[i].value) : events[i].null);
}
static void pass(unsigned n) { assert(count==n); count=0; ++tests; puts("PASS RX"); }
static void bad(const char *s) { feed(s); assert(count==1); check(0,JAC_ERROR,events[0].id,JAC_END,NULL); pass(1); }
int main(void) {
    feed("{\"REP\":\"ACTION\",\"ID\":\"10\"}\n"); check(0,JAC_ACTION,10,JAC_END,NULL); pass(1);
    feed("{\"REP\":\"ACTION\",\"ID\":\"20\",\"STATE\":\"ON\"}\r\n"); check(0,JAC_ACTION,20,JAC_STATE,"ON"); pass(1);
    feed("{\"REP\":\"ACTION\",\"ID\":\"65535\",\"TEXT\":\"a\\\"b\\\\c\\n\\t\\u00b0\\ud83d\\ude00\"}\n"); check(0,JAC_ACTION,65535,JAC_TEXT,"a\"b\\c\n\t\xc2\xb0\xf0\x9f\x98\x80"); pass(1);
    feed("{\"REP\":\"ACTION\",\"ID\":\"2\",\"LEVEL\":\"-75\"}"); assert(!count); feed("\n"); check(0,JAC_ACTION,2,JAC_LEVEL,"-75"); pass(1);
    feed("{\"REP\":\"ACTION\",\"ID\":\"3\",\"COLOR\":\"FF0000\"}\n"); check(0,JAC_ACTION,3,JAC_COLOR,"FF0000"); pass(1);
    feed("{\"REP\":\"ACTION\",\"ID\":\"4\",\"SELECTED\":\"\"}\n"); check(0,JAC_ACTION,4,JAC_SELECTED,""); pass(1);
    feed("{\"REP\":\"ACTION\",\"ID\":\"5\",\"INDEX\":\"-1\"}\n"); check(0,JAC_ACTION,5,JAC_INDEX,"-1"); pass(1);
    feed("{\"REP\":\"DATETIME\",\"YEAR\":\"2026\",\"MONTH\":\"12\",\"DAY\":\"4\",\"HOUR\":\"7\",\"MINUTE\":\"23\",\"SECOND\":\"0\",\"WEEKDAY\":\"5\"}\n");
    { const char *v[]={"2026","12","4","7","23","0","5"}; unsigned i; for(i=0;i<7;i++) check(i,JAC_DATETIME,0,JAC_YEAR+i,v[i]); } check(7,JAC_DATETIME,0,JAC_END,NULL); pass(8);
    feed("{\"REP\":\"GETCONSOLE\",\"PLATFORM\":\"LINUX\",\"VERSION\":\"1.0\",\"WIDTH\":\"640\",\"HEIGHT\":\"480\"}\n");
    check(0,JAC_GETCONSOLE,0,JAC_PLATFORM,"LINUX"); check(1,JAC_GETCONSOLE,0,JAC_VERSION,"1.0"); check(2,JAC_GETCONSOLE,0,JAC_WIDTH,"640"); check(3,JAC_GETCONSOLE,0,JAC_HEIGHT,"480"); check(4,JAC_GETCONSOLE,0,JAC_END,NULL); pass(5);
    feed("{\"REP\":\"DATETIME\",\"YEAR\":\"2026\"}\n"); check(0,JAC_DATETIME,0,JAC_YEAR,"2026"); check(1,JAC_ERROR,0,JAC_END,NULL); pass(2);
    bad("{\"REP\":\"ACTION\",\"ID\":\"1\",\"TEXT\":\"x\"}garbage\n");
    bad("{\"REP\":\"ACTION\",\"ID\":\"1\",\"TEXT\":\"x\",}\n");
    bad("{\"REP\":\"ACTION\",\"ID\":\"65536\"}\n");
    bad("{\"REP\":\"ACTION\",\"ID\":\"0\"}\n");
    bad("{\"ID\":\"1\",\"REP\":\"ACTION\"}\n");
    bad("{\"REP\":\"ACTION\",\"ID\":\"1\",\"TEXT\":\"\\u0000\"}\n");
    bad("{\"REP\":\"ACTION\",\"ID\":\"1\",\"TEXT\":\"\\ud800x\"}\n");
    bad("{\"REP\":\"ACTION\",\"ID\":\"1\",\"TEXT\":\"\xc0\xaf\"}\n");
    bad("{\"REP\":\"ACTION\",\"ID\":\"1\",\"TEXT\":123}\n");
    bad("{\"REP\":\"ACTION\",\"ID\":\"1\",\"ID\":\"2\"}\n");
    bad("{\"REP\":\"ACTION\",\"ID\":\"1\",\"UNKNOWN\":\"x\"}\n");
    { unsigned i; feed("{\"REP\":\"ACTION\",\"ID\":\"1\",\"TEXT\":\""); for(i=0;i<JAC_RX_SIZE;i++) feed("x"); feed("\"}\n"); check(0,JAC_ERROR,1,JAC_END,NULL); pass(1); }
    feed("\n\r\n{\"REP\":\"ACTION\",\"ID\":\"9\"}\n{\"REP\":\"ACTION\",\"ID\":\"8\"}\n"); check(0,JAC_ACTION,9,JAC_END,NULL); check(1,JAC_ACTION,8,JAC_END,NULL); pass(2);
    feed("{\"REP\":\"ACTION\""); jac_reset_rx(); feed("{\"REP\":\"ACTION\",\"ID\":\"7\"}\n"); check(0,JAC_ACTION,7,JAC_END,NULL); pass(1);
    feed("{\"REP\":\"CONNECT\"}"); assert(!count); feed("\n"); check(0,JAC_CONNECT,0,JAC_END,NULL); pass(1);
    feed("{\"REP\":\"DISCONNECT\"}\r\n"); check(0,JAC_DISCONNECT,0,JAC_END,NULL); pass(1);
    bad("{\"REP\":\"CONNECT\",\"ID\":\"1\"}\n");
    bad("{\"REP\":\"DISCONNECT\",\"PLATFORM\":\"LINUX\"}\n");
    bad("{\"REP\":\"CONNECT\"}garbage\n");
    feed("{\"REP\":\"DISCONNECT\"}\n{\"REP\":\"ACTION\",\"ID\":\"2\"}\n"); check(0,JAC_DISCONNECT,0,JAC_END,NULL); check(1,JAC_ACTION,2,JAC_END,NULL); pass(2);
    printf("All %u streaming RX tests passed.\n",tests); return 0;
}
