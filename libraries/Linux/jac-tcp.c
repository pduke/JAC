/* JAC - JSON Automation Console
 * File: jac-tcp.c | Description: Single-connection POSIX TCP listener
 * Author: Paul Duke | Created: 2026-12-10
 * SPDX-License-Identifier: MIT
 */
#define _GNU_SOURCE
#include "jac-tcp.h"
#include "jac-serial.h"
#include "jac-linux-stream.h"
#include <errno.h>
#include <unistd.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
int jac_tcp_open(unsigned port) {
    if (jac_linux_stream_busy()) { errno=EBUSY; return -1; }
    if (!port || port>65535) { errno=EINVAL; return -1; }
    int listener=socket(AF_INET,SOCK_STREAM|SOCK_CLOEXEC,0);
    if (listener<0) return -1;
    int one=1;
    struct sockaddr_in addr={.sin_family=AF_INET,.sin_port=htons(port),.sin_addr.s_addr=htonl(INADDR_ANY)};
    if (setsockopt(listener,SOL_SOCKET,SO_REUSEADDR,&one,sizeof one)<0 ||
        bind(listener,(struct sockaddr *)&addr,sizeof addr)<0 || listen(listener,1)<0) {
        int error=errno;close(listener);errno=error;return -1;
    }
    int fd=accept4(listener,NULL,NULL,SOCK_NONBLOCK|SOCK_CLOEXEC);
    int error=errno;close(listener);
    if(fd<0){errno=error;return -1;}
    if(setsockopt(fd,IPPROTO_TCP,TCP_NODELAY,&one,sizeof one)<0){error=errno;close(fd);errno=error;return -1;}
    return jac_linux_stream_adopt_tcp(fd);
}
void jac_tcp_close(void) { jac_serial_close(); }
int jac_tcp_error(void) { return jac_serial_error(); }
