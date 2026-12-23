/* JAC - Paul Duke - MIT. Same pi spigot, no scientific math library. */
#include "platform.h"
#include "../jcalc-pic/benchmark-pi.h"
#include "jac-client.h"
#include <stdbool.h>

enum { RESULT=3, TIME=4, KEY10=110, KEY25=125, KEY50=150 };
static uint16_t work[PI_WORK];
static char result[PI_MAX+3];
static uint32_t elapsed,last_probe;
static uint8_t selected;
static bool ready,paint_pending;
static uint8_t queue[8],head,tail;
static void send(void) { jac_send(); jac_poll(); }
static void line(void) { jac_newline(); send(); }
static void centered(const char *s) {
    jac_addtext(0,s); jac_weight(1); jac_gravity(JAC_CENTER); send(); line();
}
static void button(uint16_t key,const char *label) {
    jac_addbutton(key,label); jac_weight(1); jac_valign(JAC_FILL); jac_size(JAC_LARGE);
    jac_fgcolor("FFFFFF"); jac_bgcolor("254F70"); send();
}
/* Integer conversion only, and outside the measured interval. */
static void format_time(uint32_t ticks,char *buf) {
    char rev[10];
    uint8_t n=0;
    do { uint32_t q=ticks/10u; rev[n++]=(char)('0'+ticks-q*10u); ticks=q; } while(ticks);
    while(n) *buf++=rev[--n];
    *buf++='.'; *buf++='0'; *buf++='0'; *buf++='0'; *buf=0;
}
static void update(void) {
    jac_settext(RESULT,result); send();
    static const uint8_t keys[]={KEY10,KEY25,KEY50};
    for (uint8_t i=0;i<3;++i) {
        jac_setstyle(keys[i]); jac_bgcolor(keys[i]==selected?"28764A":"254F70"); send();
    }
    if (selected) {
        char buf[15]; format_time(elapsed,buf); jac_settext(TIME,buf); send();
    }
}
static void paint(void) {
    jac_blank(); send();
    jac_addtext(0,"Easy as \xcf\x80"); jac_weight(1); jac_gravity(JAC_CENTER); jac_size(JAC_LARGE); send(); line();
    centered("Integer spigot | Decimal places");
    button(KEY10,"10"); button(KEY25,"25"); button(KEY50,"50"); line();
    jac_addtext(RESULT,""); jac_weight(1); jac_gravity(JAC_CENTER); jac_fgcolor("A6F5B2"); jac_bgcolor("101B13"); send(); line();
    centered("Calculation time (\xc2\xb5s)");
    jac_addtext(TIME,"\xe2\x80\x94"); jac_weight(1); jac_gravity(JAC_CENTER); send(); line();
    centered("Workspace: up to 382 bytes");
    centered("PIC16F18446 | 32 MHz | Timer0 1 MHz");
    centered("Standalone integer benchmark");
    update();
}
void jac_receive(uint8_t action,uint16_t id,uint8_t field,const char *value) {
    (void)value;
    if (field!=JAC_END) return;
    if (action==JAC_CONNECT || action==JAC_DISCONNECT) {
        ready=paint_pending=false; head=tail=0;
        last_probe=platform_ticks()-PLATFORM_TICK_HZ;
    } else if (action==JAC_DATETIME && !ready) paint_pending=true;
    else if (action==JAC_ACTION && ready && (id==KEY10 || id==KEY25 || id==KEY50)) {
        uint8_t next=(head+1u)&7u;
        if (next!=tail) { queue[head]=(uint8_t)id; head=next; }
    }
}
void jpi_setup(void) {
    platform_init(); last_probe=platform_ticks()-PLATFORM_TICK_HZ;
}
void jpi_loop(void) {
    jac_poll();
    if (paint_pending) {
        paint_pending=false; ready=true;
        jac_settitle("PIC16F18446"); send(); paint();
    }
    uint32_t now=platform_ticks();
    if (!ready && now-last_probe>=PLATFORM_TICK_HZ) { last_probe=now; jac_datetime(); jac_send(); }
    if (ready && head!=tail) {
        selected=queue[tail]; tail=(tail+1u)&7u;
        uint8_t digits=selected==KEY10?10:selected==KEY25?25:50;
        uint32_t start=platform_ticks();
        pi_compute(digits,work,result);
        elapsed=platform_ticks()-start;
        update();
    }
}
#ifndef JAC_HOST_TEST
void main(void) { jpi_setup(); for (;;) jpi_loop(); }
#endif
