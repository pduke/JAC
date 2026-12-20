/* JAC - JSON Automation Console
 * File: main.c | Description: Linux scientific calculator application.
 * Author: Paul Duke | SPDX-License-Identifier: MIT
 */
#include "calculator.h"
#include "benchmark-pi.h"
#include "platform.h"
#include <jac-client.h>
#include <jac-connection.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <string.h>
#include <errno.h>
#include <signal.h>
#include <float.h>
#include <math.h>
#include <time.h>
#include <limits.h>

#define DISPLAY 1
#define TIMING 2
#define PI_RESULT 3
#define PI_TIME 4
#define KEY_BASE 100
enum { K_BENCH=K_INFO+1, K_PI10, K_PI25, K_PI50 };
static Calculator calc;
static Platform platform;
static bool ready, paintPending, session, infoPage, piPage, timed, txFailed;
static unsigned queue[32], head, tail;
static unsigned piSelected;
static char piResult[PI_MAX+3], transport[128];
static uint64_t elapsed, piElapsed, lastProbe;
static volatile sig_atomic_t stop;
static void quit(int sig) { (void)sig; stop=1; }
static void send(void) { if (jac_send()<0) txFailed=true; }
static void line(void) { jac_newline(); send(); }
static void keyline(void) { jac_newline(); jac_weight(1); send(); jac_addspace(); jac_height("2"); send(); }
static void button(unsigned key,const char *label,const char *color) {
    jac_addbutton(KEY_BASE+key,label); jac_weight(1); jac_valign(JAC_FILL); jac_size(JAC_LARGE);
    jac_fgcolor("FFFFFF"); jac_bgcolor(color); send();
}
#define NUM(k,s) button(k,s,"354252")
#define OP(k,s) button(k,s,"805322")
#define SCI(k,s) button(k,s,"254F70")
static void update(void) {
    char buf[64];
    if (calc.error) jac_settext(DISPLAY,"Error");
    else if (calc.entering) jac_settext(DISPLAY,calc.entry);
    else {
        /* Match the embedded fixed/scientific cutoffs. Only native
         * double precision changes the number of significant digits. */
        double a=fabs(calc.value);
        if (a==0) strcpy(buf,"0");
        else if (a>=0.0001 && a<1000000) {
            int places=DBL_DIG-1-(int)floor(log10(a));
            if (places<0) places=0;
            snprintf(buf,sizeof buf,"%.*f",places,calc.value);
            if (places) {
                char *end=buf+strlen(buf);
                while (end>buf && end[-1]=='0') *--end=0;
                if(end>buf && end[-1]=='.') *--end=0;
            }
        } else snprintf(buf,sizeof buf,"%.*e",DBL_DIG-1,calc.value);
        jac_settext(DISPLAY,buf);
    }
    send();
    if (timed) { snprintf(buf,sizeof buf,"%.3f",elapsed/1000.0); jac_settext(TIMING,buf); }
    else jac_settext(TIMING,"—");
    send();
    jac_setbutton(KEY_BASE+K_MODE,calc.radians?"RAD":"DEG"); send();
}
static void info_value(const char *s) {
    jac_addtext(0,s); jac_weight(1); jac_gravity(JAC_CENTER); send(); line();
}
static void paint_info(void) {
    char buf[192];
    platform_read(&platform);
    jac_blank(); send();
    snprintf(buf,sizeof buf,"%s Hardware information",platform.title); info_value(buf);
    info_value(platform.model); info_value(platform.cpu);
    info_value(platform.ram);
    info_value(platform.os);
    snprintf(buf,sizeof buf,"%s | %s logical CPUs | %s",platform.arch,platform.cores,platform.fp); info_value(buf);
    info_value("Configured CPU clock (CPU 0 maximum)");
    info_value(platform.maximum);
    info_value("Current CPU clock (CPU 0)");
    info_value(platform.clock);
    info_value("Double: bits / guaranteed decimal digits");
    snprintf(buf,sizeof buf,"%zu / %d",sizeof(double)*CHAR_BIT,DBL_DIG); info_value(buf);
    info_value("Transport");
    info_value(transport);
    snprintf(buf,sizeof buf,"CLOCK_MONOTONIC | Resolution: %s",platform.resolution); info_value(buf);
    info_value("JAC 1.0 | Linux Calculator");
    SCI(K_INFO,"Back to calculator"); line();
}
static void pi_update(void) {
    char buf[64];
    jac_settext(PI_RESULT,piResult); send();
    for (unsigned k=K_PI10;k<=K_PI50;++k) {
        jac_setstyle(KEY_BASE+k); jac_bgcolor(k==piSelected?"28764A":"254F70"); send();
    }
    if (*piResult) {
        snprintf(buf,sizeof buf,"%.3f",piElapsed/1000.0);
        jac_settext(PI_TIME,buf); send();
    }
}
static void paint_pi(void) {
    jac_blank(); send();
    jac_addtext(0,"Easy as π"); jac_weight(1); jac_gravity(JAC_CENTER); jac_size(JAC_LARGE); send(); line();
    info_value("Integer spigot | Decimal places");
    SCI(K_PI10,"10"); SCI(K_PI25,"25"); SCI(K_PI50,"50"); line();
    jac_addtext(PI_RESULT,""); jac_weight(1); jac_gravity(JAC_CENTER);
    jac_fgcolor("A6F5B2"); jac_bgcolor("101B13"); send(); line();
    info_value("Calculation time (µs)");
    jac_addtext(PI_TIME,"—"); jac_weight(1); jac_gravity(JAC_CENTER); send(); line();
    char buf[64]; snprintf(buf,sizeof buf,"Workspace: up to %zu bytes",PI_WORK*sizeof(uint16_t)); info_value(buf);
    SCI(K_BENCH,"Back to calculator"); line();
    pi_update();
}
static void run_pi(uint8_t digits) {
    uint16_t work[PI_WORK];
    uint64_t start=timer_ns();
    pi_compute(digits,work,piResult);
    piElapsed=timer_ns()-start;
}
static void paint(void) {
    if (infoPage) { paint_info(); return; }
    if (piPage) { paint_pi(); return; }
    char heading[128]; snprintf(heading,sizeof heading,"%s Scientific Calculator",platform.title);
    jac_blank(); send();
    jac_addtext(0,heading); jac_weight(1); jac_gravity(JAC_CENTER); jac_size(JAC_LARGE); send(); line();
    jac_addtext(DISPLAY,"0"); jac_weight(1); jac_size(JAC_LARGE); jac_gravity(JAC_RIGHT); jac_fgcolor("A6F5B2"); jac_bgcolor("101B13"); jac_valign(JAC_FILL); send(); keyline();
    jac_addtext(0,"Calculation time (µs): "); send();
    jac_addtext(TIMING,"—"); jac_weight(1); jac_gravity(JAC_RIGHT); send(); line();
    SCI(K_MODE,"DEG"); SCI(K_PI,"π"); button(K_CLEAR,"AC","9E3434"); OP(K_DEL,"DEL"); keyline();
    SCI(K_SIN,"sin"); SCI(K_COS,"cos"); SCI(K_TAN,"tan"); SCI(K_SQRT,"√x"); keyline();
    SCI(K_ASIN,"asin"); SCI(K_ACOS,"acos"); SCI(K_ATAN,"atan"); SCI(K_CBRT,"∛x"); keyline();
    SCI(K_LN,"ln"); SCI(K_LOG,"log"); SCI(K_EXP,"eˣ"); SCI(K_EXP10,"10ˣ"); keyline();
    SCI(K_SQUARE,"x²"); SCI(K_POWER,"xʸ"); SCI(K_RECIP,"1/x"); SCI(K_ABS,"|x|"); keyline();
    SCI(K_MC,"MC"); SCI(K_MR,"MR"); SCI(K_MPLUS,"M+"); SCI(K_MMINUS,"M−"); keyline();
    NUM(7,"7"); NUM(8,"8"); NUM(9,"9"); OP(K_DIV,"÷"); keyline();
    NUM(4,"4"); NUM(5,"5"); NUM(6,"6"); OP(K_MUL,"×"); keyline();
    NUM(1,"1"); NUM(2,"2"); NUM(3,"3"); OP(K_SUB,"−"); keyline();
    NUM(K_SIGN,"±"); NUM(0,"0"); NUM(K_DOT,"."); OP(K_ADD,"+"); keyline();
    SCI(K_EE,"EE"); button(K_EQ,"=","28764A"); SCI(K_INFO,"Info"); SCI(K_BENCH,"Easy as π"); keyline();

    platform_read(&platform);
    char fp[96]; snprintf(fp,sizeof fp,"Native Linux | %s",platform.fp); info_value(fp);
    char footer[224];
    snprintf(footer,sizeof footer,"%s | %s",platform.clock,transport);
    info_value(footer);
    update();
}

static void reset_session(bool active) {
    ready=paintPending=false; session=active; head=tail=0;
    lastProbe=timer_ns()-1000000000ULL;
}
void jac_receive(uint8_t action,uint16_t id,uint8_t field,const char *value) {
    (void)value;
    if(field!=JAC_END) return;
    if(action==JAC_CONNECT || action==JAC_DISCONNECT) reset_session(action==JAC_CONNECT);
    else if(action==JAC_DATETIME && session && !ready) paintPending=true;
    else if(action==JAC_ACTION && ready && id>=KEY_BASE && id<=KEY_BASE+K_PI50) {
        unsigned next=(head+1)%32;
        if(next!=tail) { queue[head]=id-KEY_BASE; head=next; }
    }
}
static void handle_key(unsigned key) {
    if(piPage) {
        if(key==K_BENCH) { piPage=false; head=tail=0; paint(); }
        else if(key>=K_PI10 && key<=K_PI50) {
            piSelected=key;
            run_pi(key==K_PI10?10:key==K_PI25?25:50);
            pi_update();
        }
        return;
    }
    if(!infoPage && key==K_BENCH) { piPage=true; head=tail=0; paint(); return; }
    if(key==K_INFO) { infoPage=!infoPage; head=tail=0; paint(); return; }
    if(infoPage || key>K_INFO) return;
    uint64_t start=timer_ns();
    bool calculated=calc_key(&calc,(uint8_t)key);
    uint64_t duration=timer_ns()-start;
    if(calculated) { elapsed=duration; timed=true; }
    if(key==K_CLEAR) timed=false;
    update();
}
static void loop(void) {
    if(jac_connection_poll()) { txFailed=false; reset_session(true); }
    if(!jac_connection_connected()) { if(session) reset_session(false); return; }
    jac_poll();
    if(!jac_connection_connected()) return;
    if(txFailed) { txFailed=false; reset_session(true); }
    if(paintPending && session) {
        paintPending=false; ready=true;
        jac_settitle(platform.title); send(); paint();
    } else if(session && !ready) {
        uint64_t now=timer_ns();
        if(now-lastProbe>=1000000000ULL) { lastProbe=now; jac_datetime(); send(); }
    } else if(ready && head!=tail) {
        unsigned key=queue[tail]; tail=(tail+1)%32;
        handle_key(key);
    }
}
static int number(const char *s,unsigned long max,unsigned *out) {
    char *end; errno=0;
    unsigned long n=strtoul(s,&end,10);
    if(*s<'0'||*s>'9'||*end||errno||!n||n>max) return 0;
    *out=(unsigned)n; return 1;
}
int main(int argc,char **argv) {
    int result;
    unsigned n;
    if(argc==3 && !strcmp(argv[1],"--tcp") && number(argv[2],65535,&n)) {
        snprintf(transport,sizeof transport,"TCP/IP port %u",n);
        result=jac_connection_tcp(n);
    } else if(argc==2 && !strcmp(argv[1],"--bluetooth")) {
        strcpy(transport,"Bluetooth SPP"); result=jac_connection_spp();
    } else if(argc==3 && !strcmp(argv[1],"--bluetooth") && number(argv[2],30,&n)) {
        snprintf(transport,sizeof transport,"Bluetooth RFCOMM channel %u",n);
        result=jac_connection_bluetooth(n);
    } else if((argc==2 || argc==3) && argv[1][0]!='-') {
        n=115200;
        if(argc==3 && !number(argv[2],UINT_MAX,&n)) goto usage;
        snprintf(transport,sizeof transport,"Serial %.80s | %u baud",argv[1],n);
        result=jac_connection_serial(argv[1],n,8,'N',1,'N');
    } else goto usage;
    if(result<0) { perror(transport); return 1; }
    platform_read(&platform);
    printf("JAC Calculator | %s | %s\n",platform.title,transport); fflush(stdout);
    signal(SIGINT,quit); signal(SIGTERM,quit);
    while(!stop) {
        loop();
        const struct timespec delay={0,10000000};
        nanosleep(&delay,NULL);
    }
    jac_connection_close(); return 0;
usage:
    fprintf(stderr,"Usage: jcalc-linux --tcp PORT\n"
                   "       jcalc-linux --bluetooth [CHANNEL]\n"
                   "       jcalc-linux DEVICE [BAUD]\n");
    return 2;
}
