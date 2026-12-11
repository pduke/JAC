/* JAC - JSON Automation Console
 * File: jac-connection.c | Description: Cooperative Linux transport recovery
 * Author: Paul Duke | Created: 2026-12-10
 * SPDX-License-Identifier: MIT
 */
#include "jac-connection.h"
#include "jac-serial.h"
#include "jac-tcp.h"
#include "jac-bluetooth.h"
#include "jac-spp.h"
#include "jac-linux-stream.h"
#include <errno.h>
#include <stdint.h>
#include <time.h>
static enum { NONE, SERIAL, TCP, BLUETOOTH, SPP } mode;
static const char *device;
static unsigned rate, bits, stops, interval=1000;
static char parity, flow;
static uint64_t next;
static uint64_t millis(void) {
    struct timespec t;
    if (clock_gettime(CLOCK_MONOTONIC,&t)<0) return 0;
    return (uint64_t)t.tv_sec*1000 + t.tv_nsec/1000000;
}
int jac_connection_serial(const char *path,unsigned baud,unsigned b,char p,unsigned s,char f) {
    if(mode!=NONE || jac_linux_stream_busy()) { errno=EBUSY;return -1; }
    if(jac_serial_validate(path,baud,b,p,s,f)<0) return -1;
    device=path;rate=baud;bits=b;parity=p;stops=s;flow=f;next=0;mode=SERIAL;jac_linux_stream_nonblocking(1);return 0;
}
int jac_connection_tcp(unsigned port) {
    if(mode!=NONE || jac_linux_stream_busy()) { errno=EBUSY;return -1; }
    if(jac_tcp_open(port)<0) return -1;
    mode=TCP;jac_linux_stream_nonblocking(1);return 0;
}
int jac_connection_bluetooth(unsigned channel) {
    if(mode!=NONE || jac_linux_stream_busy()) { errno=EBUSY;return -1; }
    if(jac_bluetooth_open(channel)<0)return -1;
    mode=BLUETOOTH;jac_linux_stream_nonblocking(1);return 0;
}
int jac_connection_spp(void) {
    if(mode!=NONE || jac_linux_stream_busy()){errno=EBUSY;return -1;}
    if(jac_spp_open()<0)return -1;
    mode=SPP;jac_linux_stream_nonblocking(1);return 0;
}
void jac_connection_retry(unsigned ms) { interval=ms?ms:1; }
int jac_connection_connected(void) { return mode!=NONE && jac_linux_stream_busy() && !jac_serial_error(); }
int jac_connection_poll(void) {
    if(mode==NONE) return 0;
    if(mode==SPP && jac_spp_poll()>0)return 1;
    if(jac_linux_stream_busy()) {
        if(!jac_serial_error() && jac_linux_stream_flush()==0) return 0;
        jac_serial_close();next=millis()+interval;
    }
    if(mode==TCP) return jac_tcp_poll()>0;
    if(mode==BLUETOOTH) return jac_bluetooth_poll()>0;
    if(mode==SPP)return 0;
    uint64_t now=millis();
    if(now<next) return 0;
    next=now+interval;
    return jac_serial_open(device,rate,bits,parity,stops,flow)==0;
}
void jac_connection_close(void) {
    if(mode==TCP) jac_tcp_close();
    else if(mode==BLUETOOTH) jac_bluetooth_close();
    else if(mode==SPP) jac_spp_close();
    else if(mode==SERIAL) jac_serial_close();
    if(mode!=NONE) jac_linux_stream_nonblocking(0);
    mode=NONE;
}
