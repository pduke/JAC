/* JAC - JSON Automation Console
 * File: serial-test.c | Description: Real Linux PTY transport regression
 * Author: Paul Duke | Created: 2026-12-08
 * SPDX-License-Identifier: MIT
 */
#include "jac-client.h"
#include "jac-serial.h"
#include <assert.h>
#include <errno.h>
#include <pty.h>
#include <poll.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
static unsigned connected;
void jac_receive(uint8_t action,uint16_t id,uint8_t field,const char *value) {
    (void)id; (void)field; (void)value;
    if (action == JAC_CONNECT) ++connected;
}
int main(void) {
    int master,slave; char path[128], buf[128];
    assert(openpty(&master,&slave,path,NULL,NULL)==0);
    assert(jac_serial_open(path,123,8,'N',1,'N')==-1 && errno==EINVAL);
    assert(jac_serial_open(path,115200,8,'N',1,'N')==0);
    assert(jac_read()==-1 && !jac_serial_error());
    assert(jac_datetime()==0 && jac_send()==0);
    const char *req="{\"REQ\":\"DATETIME\"}\n";
    size_t used=0;
    while (used<strlen(req)) {
        struct pollfd p={master,POLLIN,0}; assert(poll(&p,1,1000)==1);
        ssize_t n=read(master,buf+used,sizeof buf-used); assert(n>0); used+=(size_t)n;
    }
    assert(used==strlen(req) && !memcmp(buf,req,used));
    const char *rep="{\"REP\":\"CONNECT\"}\n";
    assert(write(master,rep,strlen(rep))==(ssize_t)strlen(rep));
    for (unsigned i=0;i<100 && !connected;i++) { struct pollfd p={slave,POLLIN,0}; poll(&p,1,10); jac_poll(); }
    assert(connected==1);
    close(master); close(slave); jac_poll(); assert(jac_serial_error()!=0);
    jac_serial_close();
    assert(openpty(&master,&slave,path,NULL,NULL)==0);
    assert(jac_serial_open(path,115200,8,'N',1,'N')==0 && !jac_serial_error());
    jac_serial_close(); close(master); close(slave);
    puts("Linux serial PTY regression passed"); return 0;
}
