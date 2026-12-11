/* JAC - JSON Automation Console | Paul Duke | SPDX-License-Identifier: MIT */
#include "jac-client.h"
#include "jac-serial.h"
#include "jac-linux-stream.h"
#include <assert.h>
#include <errno.h>
#include <stdio.h>
#include <sys/socket.h>
#include <unistd.h>
#ifndef JAC_LINUX_TX_CAPACITY
#define JAC_LINUX_TX_CAPACITY 16384U
#endif
void jac_receive(uint8_t a,uint16_t i,uint8_t f,const char *v) {(void)a;(void)i;(void)f;(void)v;}
static void pair(int p[2]) {
    assert(socketpair(AF_UNIX,SOCK_STREAM|SOCK_NONBLOCK,0,p)==0);
    int size=1024;
    assert(setsockopt(p[0],SOL_SOCKET,SO_SNDBUF,&size,sizeof size)==0);
    assert(jac_linux_stream_adopt_socket(p[0])==0);
}
int main(void) {
    int p[2]; unsigned received=0, produced=0;
    unsigned char buf[701];
    jac_linux_stream_nonblocking(1); pair(p);
    /* Force partial writes and EAGAIN, then wrap the ring repeatedly. */
    for (;produced<JAC_LINUX_TX_CAPACITY;produced++) assert(jac_write(produced%251)==0);
    assert(jac_linux_stream_flush()==0 && !jac_serial_error());
    assert(jac_linux_stream_flush()==0 && !jac_serial_error());
    for(unsigned rounds=0; received<3*JAC_LINUX_TX_CAPACITY && rounds<10000;rounds++) {
        ssize_t n=read(p[1],buf,sizeof buf);
        if(n>0) {
            for(ssize_t i=0;i<n;i++,received++) assert(buf[i]==received%251);
            for(ssize_t i=0;i<n && produced<3*JAC_LINUX_TX_CAPACITY;i++,produced++) assert(jac_write(produced%251)==0);
        } else assert(n<0 && (errno==EAGAIN||errno==EWOULDBLOCK));
        assert(jac_linux_stream_flush()==0 && !jac_serial_error());
    }
    assert(received==3*JAC_LINUX_TX_CAPACITY);
    for(unsigned i=0;i<JAC_LINUX_TX_CAPACITY;i++) assert(jac_write('x')==0);
    assert(jac_write('x')==-1 && jac_serial_error()==ENOBUFS);
    jac_serial_close(); close(p[1]); pair(p);
    assert(jac_write('z')==0 && jac_linux_stream_flush()==0);
    assert(read(p[1],buf,sizeof buf)==1 && buf[0]=='z');
    close(p[1]); assert(jac_write('x')==0);
    assert(jac_linux_stream_flush()==-1 && jac_serial_error()!=0);
    jac_serial_close(); jac_linux_stream_nonblocking(0);
    puts("Managed stream buffering, backpressure, wrap, overflow and reset passed");
    return 0;
}
