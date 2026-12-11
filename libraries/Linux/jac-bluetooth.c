/* JAC - JSON Automation Console | Paul Duke | SPDX-License-Identifier: MIT */
#define _GNU_SOURCE
#include "jac-bluetooth.h"
#include "jac-rfcomm-socket.h"
#include "jac-linux-stream.h"
#include "jac-serial.h"
static int listener=-1;
int jac_bluetooth_open(unsigned channel) {
    struct jac_rfcomm_addr address;
    if(listener>=0||jac_linux_stream_busy()){errno=EBUSY;return -1;}
    if(jac_rfcomm_address(&address,NULL,channel)<0)return -1;
    listener=jac_rfcomm_socket();if(listener<0)return -1;
    if(bind(listener,(struct sockaddr *)&address,sizeof address)<0||listen(listener,1)<0){int e=errno;close(listener);listener=-1;errno=e;return -1;}
    return 0;
}
int jac_bluetooth_poll(void) {
    if(listener<0){errno=EBADF;return -1;}
    if(jac_linux_stream_busy())return 0;
    int fd=accept4(listener,NULL,NULL,SOCK_NONBLOCK|SOCK_CLOEXEC);
    if(fd<0)return (errno==EAGAIN||errno==EWOULDBLOCK||errno==EINTR)?0:-1;
    return jac_linux_stream_adopt_socket(fd)==0?1:-1;
}
void jac_bluetooth_close(void){jac_serial_close();if(listener>=0)close(listener);listener=-1;}
