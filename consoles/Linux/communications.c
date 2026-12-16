/* JAC - JSON Automation Console
 * File: communications.c
 * Description: Nonblocking POSIX serial transport, independent of GTK/JSON.
 * Author: Paul Duke | Created: 2026-12-02
 * SPDX-License-Identifier: MIT
 */
#define _DEFAULT_SOURCE
#include "communications.h"
#include "serial-baud.h"
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <termios.h>
#include <time.h>
#include <sys/ioctl.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <unistd.h>
#define TX_LIMIT (1024u * 1024u)
struct JacCommunications {
    int fd;
    char rx[JAC_WIRE_LIMIT+2], error[256];
    size_t used, tx_start, tx_end;
    long long tx_until, rx_until;
    bool discard, failed, tcp, bluetooth;
    unsigned char tx[TX_LIMIT];
    JacCommCallback line, report;
    void *data;
};
static long long monotonic_ms(void);
static bool activity(const JacCommunications *c, long long until) {
    long long now=monotonic_ms();
    return jac_comm_connected(c) && now>=0 && now<until;
}
bool jac_comm_tx_active(const JacCommunications *c) {return c && activity(c,c->tx_until);}
bool jac_comm_rx_active(const JacCommunications *c) {return c && activity(c,c->rx_until);}
JacCommunications *jac_comm_new(JacCommCallback line, JacCommCallback error, void *data) {
    JacCommunications *c=calloc(1,sizeof *c);
    if(c) {c->fd=-1;c->line=line;c->report=error;c->data=data;}
    return c;
}
void jac_comm_close(JacCommunications *c) {
    if(c->fd>=0) close(c->fd);
    c->tx_until=c->rx_until=0;
    c->fd=-1;c->used=c->tx_start=c->tx_end=0;c->discard=c->failed=c->tcp=c->bluetooth=false;
}
void jac_comm_free(JacCommunications *c) {if(c){jac_comm_close(c);free(c);}}
bool jac_comm_connected(const JacCommunications *c) {return c && c->fd>=0;}
const char *jac_comm_error(const JacCommunications *c) {return c->error;}
static bool fail(JacCommunications *c,const char *message) {
    snprintf(c->error,sizeof c->error,"%s",message);jac_comm_close(c);return false;
}
static bool sysfail(JacCommunications *c) {return fail(c,strerror(errno));}
static bool adopt_socket(JacCommunications *c,int fd,bool tcp) {
    jac_comm_close(c);c->error[0]=0;c->fd=fd;c->tcp=true;c->bluetooth=!tcp;
    if(fd<0)return fail(c,"Invalid stream socket");
    int flags=fcntl(fd,F_GETFL), one=1;
    if(flags<0 || fcntl(fd,F_SETFL,flags|O_NONBLOCK)<0 ||
       fcntl(fd,F_SETFD,FD_CLOEXEC)<0 ||
       (tcp && setsockopt(fd,IPPROTO_TCP,TCP_NODELAY,&one,sizeof one)<0))return sysfail(c);
    return true;
}
bool jac_comm_adopt_tcp(JacCommunications *c,int fd) {return adopt_socket(c,fd,true);}
bool jac_comm_adopt_bluetooth(JacCommunications *c,int fd) {return adopt_socket(c,fd,false);}
static ssize_t send_bytes(JacCommunications *c) {
    size_t n=c->tx_end-c->tx_start;
    ssize_t written=c->tcp?send(c->fd,c->tx+c->tx_start,n,MSG_NOSIGNAL):write(c->fd,c->tx+c->tx_start,n);
    if(written>0)c->tx_until=monotonic_ms()+100;
    return written;
}
static speed_t speed(unsigned n) {
    switch(n) {
#define RATE(n) case n: return B##n
    RATE(1200); RATE(2400); RATE(4800); RATE(9600); RATE(19200); RATE(38400); RATE(57600); RATE(115200); RATE(230400); RATE(460800); RATE(500000); RATE(921600); RATE(1000000); RATE(1152000); RATE(2000000);
#undef RATE
    default:return 0;
    }
}
bool jac_comm_open(JacCommunications *c,const char *path,unsigned baud,unsigned bits,const char *parity,unsigned stop,const char *flow) {
    jac_comm_close(c);c->error[0]=0;
    bool custom=baud==250000;
    speed_t rate=custom?B115200:speed(baud);
    if(!rate || bits<5 || bits>8 || (stop!=1 && stop!=2)) return fail(c,"Invalid serial settings");
    c->fd=open(path,O_RDWR|O_NOCTTY|O_NONBLOCK|O_CLOEXEC);
    if(c->fd<0)return sysfail(c);
    struct termios t;
    if(tcgetattr(c->fd,&t)<0)return sysfail(c);
    cfmakeraw(&t);t.c_cflag &= ~(CSIZE|PARENB|PARODD|CSTOPB|CRTSCTS);
    t.c_cflag |= CLOCAL|CREAD;
    const tcflag_t sizes[]={CS5,CS6,CS7,CS8};t.c_cflag|=sizes[bits-5];
    t.c_iflag &= ~(IXON|IXOFF|IXANY|INPCK);
    if(strcmp(parity,"None")) {t.c_cflag|=PARENB;t.c_iflag|=INPCK;if(!strcmp(parity,"Odd"))t.c_cflag|=PARODD;else if(strcmp(parity,"Even"))return fail(c,"Invalid parity");}
    if(stop==2)t.c_cflag|=CSTOPB;
    if(!strcmp(flow,"RTS/CTS"))t.c_cflag|=CRTSCTS;
    else if(!strcmp(flow,"XON/XOFF"))t.c_iflag|=IXON|IXOFF;
    else if(strcmp(flow,"None"))return fail(c,"Invalid flow control");
    t.c_cc[VMIN]=1;t.c_cc[VTIME]=0;
    if(cfsetispeed(&t,rate)<0 || cfsetospeed(&t,rate)<0 || tcsetattr(c->fd,TCSANOW,&t)<0)return sysfail(c);
    if(custom && jac_serial_set_custom_baud(c->fd,baud)<0)return sysfail(c);
    return true;
}
bool jac_comm_send(JacCommunications *c,const char *line) {
    if(!jac_comm_connected(c)||c->failed)return false;
    size_t n=strlen(line), pending=c->tx_end-c->tx_start;
    if(n>=TX_LIMIT || n+1>TX_LIMIT-pending) {c->failed=true;return false;}
    if(n+1>TX_LIMIT-c->tx_end){memmove(c->tx,c->tx+c->tx_start,pending);c->tx_start=0;c->tx_end=pending;}
    memcpy(c->tx+c->tx_end,line,n);c->tx_end+=n;c->tx[c->tx_end++]='\n';return true;
}
bool jac_comm_output_pending(const JacCommunications *c) {
    return c && c->tx_end>c->tx_start;
}
bool jac_comm_send_connect_line(JacCommunications *c,const char *line) {
    if(!jac_comm_connected(c))return false;
    return (c->tcp || jac_comm_send(c,"")) && jac_comm_send(c,line);
}
bool jac_comm_send_connect(JacCommunications *c) {
    return jac_comm_send_connect_line(c,"{\"REP\":\"CONNECT\"}");
}
static void feed(JacCommunications *c,unsigned char ch) {
    if(ch=='\n') {
        if(!c->discard) {
            if(c->used && c->rx[c->used-1]=='\r')c->used--;
            if(c->used>JAC_WIRE_LIMIT){if(c->report)c->report(c->data,"INVALIDJSON: message exceeds 64 KiB");}
            else if(c->used){c->rx[c->used]=0;if(c->line)c->line(c->data,c->rx);}
        }
        c->used=0;c->discard=false;return;
    }
    if(c->discard)return;
    if(!ch || c->used>=JAC_WIRE_LIMIT+1) {
        c->discard=true;c->used=0;
        if(c->report)c->report(c->data,ch?"INVALIDJSON: message exceeds 64 KiB":"INVALIDJSON: embedded NUL byte");
        return;
    }
    c->rx[c->used++]=(char)ch;
}
bool jac_comm_poll(JacCommunications *c) {
    if(!jac_comm_connected(c))return false;
    if(c->failed)return fail(c,"Transmit queue exceeded 1 MiB");
    struct pollfd p={.fd=c->fd,.events=POLLIN|(c->tx_end>c->tx_start?POLLOUT:0)};
    int r=poll(&p,1,0);
    if(r<0)return errno==EINTR?true:sysfail(c);
    if((p.revents&(POLLERR|POLLHUP|POLLNVAL)) && !(c->tcp && (p.revents&POLLIN)))return fail(c,c->tcp?"Socket connection lost":"Serial device lost");
    if(p.revents&POLLIN) {
        unsigned char bytes[4096];ssize_t n=read(c->fd,bytes,sizeof bytes);
        if(n==0)return fail(c,c->tcp?"Socket connection closed":"Serial device closed");
        if(n<0 && errno!=EAGAIN && errno!=EWOULDBLOCK && errno!=EINTR)return sysfail(c);
        if(n>0)c->rx_until=monotonic_ms()+100;
        for(ssize_t i=0;i<n;i++)feed(c,bytes[i]);
    }
    if(c->failed)return fail(c,"Transmit queue exceeded 1 MiB");
    if((p.revents&POLLOUT) && c->tx_end>c->tx_start) {
        ssize_t n=send_bytes(c);
        if(n<0 && errno!=EAGAIN && errno!=EWOULDBLOCK && errno!=EINTR)return sysfail(c);
        if(n>0)c->tx_start+=(size_t)n;
        if(c->tx_start==c->tx_end)c->tx_start=c->tx_end=0;
    }
    return true;
}

/* Bounded best-effort drain: never use an unbounded tcdrain on a stalled port.
 * Driver queue empty is not proof of reception by the remote application. */
static long long monotonic_ms(void) {
    struct timespec ts;
    if(clock_gettime(CLOCK_MONOTONIC,&ts)<0)return -1;
    return (long long)ts.tv_sec*1000+ts.tv_nsec/1000000;
}
bool jac_comm_flush(JacCommunications *c,unsigned timeout_ms) {
    if(!jac_comm_connected(c)||c->failed)return false;
    long long start=monotonic_ms();
    if(start<0)return false;
    for(;;) {
        long long now=monotonic_ms();
        if(now<0||now-start>=timeout_ms)return false;
        int wait=(int)(timeout_ms-(now-start));
        if(c->tx_start==c->tx_end) {
            /* RFCOMM may not expose a TTY output queue. All bytes have
             * reached the socket; peer delivery is not guaranteed. */
            if(c->bluetooth)return true;
            int queued=0;
            if(ioctl(c->fd,TIOCOUTQ,&queued)<0)return false;
            if(!queued)return true;
            /* Do not spin on a driver whose output is flow-controlled. */
            if(poll(NULL,0,wait>5?5:wait)<0 && errno!=EINTR)return false;
            continue;
        }
        struct pollfd p={.fd=c->fd,.events=POLLOUT};
        int r=poll(&p,1,wait);
        if(r<0){if(errno==EINTR)continue;return false;}
        if(!r || (p.revents&(POLLERR|POLLHUP|POLLNVAL)))return false;
        if(p.revents&POLLOUT) {
            ssize_t n=send_bytes(c);
            if(n<0 && errno!=EAGAIN && errno!=EWOULDBLOCK && errno!=EINTR)return false;
            if(n>0)c->tx_start+=(size_t)n;
        }
    }
}
