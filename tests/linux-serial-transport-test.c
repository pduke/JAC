/* JAC - JSON Automation Console | Paul Duke | MIT */
#define _DEFAULT_SOURCE
#include "../consoles/Linux/communications.h"
#include "../consoles/Linux/serial-session.h"
#include <assert.h>
#include <errno.h>
#include <fcntl.h>
#include <pty.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <termios.h>
static unsigned lines, errors;
static char received[JAC_WIRE_LIMIT+1];
static void line(void *data,const char *s){(void)data;lines++;strcpy(received,s);}
static void error(void *data,const char *s){(void)data;assert(*s);errors++;}
static void put(JacCommunications *c,int fd,const char *s,size_t n){
    while(n){size_t amount=n>512?512:n;ssize_t w=write(fd,s,amount);assert(w>0);s+=w;n-=w;assert(jac_comm_poll(c));}
}
int main(void){
    int master,slave;char path[128],buf[128]={0};
    assert(openpty(&master,&slave,path,NULL,NULL)==0);
    close(slave);assert(fcntl(master,F_SETFL,O_NONBLOCK)==0);
    /* Custom device paths may be stable aliases to dynamically allocated PTYs. */
    char dir[]="/tmp/jac-serial-test-XXXXXX", alias[256];
    assert(mkdtemp(dir));
    assert(snprintf(alias,sizeof alias,"%s/console",dir)>0);
    assert(symlink(path,alias)==0);
    JacCommunications *c=jac_comm_new(line,error,NULL);assert(c);
    const struct { unsigned baud; speed_t speed; } rates[]={
        {500000,B500000},{1000000,B1000000},{1152000,B1152000},{2000000,B2000000}
    };
    for(size_t i=0;i<sizeof rates/sizeof rates[0];i++){
        assert(jac_comm_open(c,alias,rates[i].baud,8,"None",1,"None"));
        int check=open(alias,O_RDWR|O_NOCTTY);assert(check>=0);
        struct termios settings;assert(tcgetattr(check,&settings)==0);
        assert(cfgetispeed(&settings)==rates[i].speed && cfgetospeed(&settings)==rates[i].speed);
        close(check);jac_comm_close(c);
    }
    /* The custom-rate helper verifies exact input/output readback via TCGETS2. */
    assert(jac_comm_open(c,alias,250000,8,"None",1,"None"));
    jac_comm_close(c);
    assert(!jac_comm_open(c,alias,250001,8,"None",1,"None"));
    assert(jac_comm_open(c,alias,115200,8,"None",1,"None"));
    assert(!jac_comm_tx_active(c)&&!jac_comm_rx_active(c));
    put(c,master,"{\"REQ\":",7);assert(lines==0);
    assert(jac_comm_rx_active(c)&&!jac_comm_tx_active(c));
    const char *tail="\"DATETIME\"}\r\n\n";put(c,master,tail,strlen(tail));
    assert(lines==1&&!strcmp(received,"{\"REQ\":\"DATETIME\"}"));
    assert(jac_comm_send(c,"{\"REP\":\"DATETIME\"}"));assert(!jac_comm_tx_active(c));assert(jac_comm_poll(c));
    assert(jac_comm_tx_active(c));usleep(150000);assert(!jac_comm_tx_active(c)&&!jac_comm_rx_active(c));
    ssize_t n=read(master,buf,sizeof buf-1);assert(n>0&&!strcmp(buf,"{\"REP\":\"DATETIME\"}\n"));
    static char big[JAC_WIRE_LIMIT+2];memset(big,'a',sizeof big);
    put(c,master,big,JAC_WIRE_LIMIT);put(c,master,"\r\n",2);assert(lines==2&&strlen(received)==JAC_WIRE_LIMIT);
    put(c,master,big,sizeof big);put(c,master,"\nOK\n",4);assert(errors==1&&lines==3&&!strcmp(received,"OK"));
    put(c,master,"bad\0data\nOK\n",12);assert(errors==2&&lines==4&&!strcmp(received,"OK"));
    put(c,master,"partial",7);assert(jac_comm_send(c,"stale"));jac_comm_close(c);
    assert(!jac_comm_tx_active(c)&&!jac_comm_rx_active(c));
    assert(!jac_comm_send(c,"not connected"));assert(jac_comm_open(c,alias,9600,8,"None",1,"None"));
    put(c,master,"new\n",4);assert(lines==5&&!strcmp(received,"new"));
    assert(jac_comm_poll(c));assert(read(master,buf,sizeof buf)<0&&errno==EAGAIN);
    assert(!jac_comm_output_pending(c));
    assert(jac_comm_send_connect(c));
    assert(jac_comm_output_pending(c));
    assert(jac_comm_send(c,"{\"REP\":\"DISCONNECT\"}"));
    assert(jac_comm_flush(c,250));assert(!jac_comm_output_pending(c));jac_comm_close(c);
    memset(buf,0,sizeof buf);n=read(master,buf,sizeof buf-1);
    assert(n>0&&!strcmp(buf,"\n{\"REP\":\"CONNECT\"}\n{\"REP\":\"DISCONNECT\"}\n"));
    assert(jac_comm_open(c,alias,115200,8,"None",1,"None"));
    assert(jac_comm_send_connect_line(c,"{\"RP\":\"CN\"}"));
    assert(jac_comm_flush(c,250));
    memset(buf,0,sizeof buf);n=read(master,buf,sizeof buf-1);
    assert(n>0&&!strcmp(buf,"\n{\"RP\":\"CN\"}\n"));
    close(master);assert(!jac_comm_poll(c));assert(!jac_comm_connected(c));
    assert(unlink(alias)==0);assert(rmdir(dir)==0);
    JacSerialSession session;
    jac_serial_session_start(&session,100);
    assert(!jac_serial_session_retry(&session,1099));
    assert(jac_serial_session_retry(&session,1100));
    assert(!jac_serial_session_retry(&session,1101));
    for(int64_t now=2100;now<=60100;now+=1000)
        assert(jac_serial_session_retry(&session,now));
    jac_serial_session_stop(&session); /* successful DATETIME or disconnect */
    assert(!jac_serial_session_retry(&session,61100));
    jac_serial_session_start(&session,62000);
    assert(!jac_serial_session_retry(&session,62999));
    assert(jac_serial_session_retry(&session,63000));
    jac_serial_session_stop(&session);
    assert(!jac_serial_session_retry(&session,64000));
    jac_comm_free(c);puts("Serial transport tests passed");return 0;
}
