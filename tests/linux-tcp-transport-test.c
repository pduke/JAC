/* JAC - JSON Automation Console
 * File: linux-tcp-transport-test.c | Description: Console TCP stream regression
 * Author: Paul Duke | Created: 2026-12-10
 * SPDX-License-Identifier: MIT
 */
#define _DEFAULT_SOURCE
#include "../consoles/Linux/communications.h"
#include <assert.h>
#include <netinet/in.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>
static unsigned lines;
static char received[128];
static void line(void *data,const char *s) {(void)data;lines++;snprintf(received,sizeof received,"%s",s);}
int main(void) {
    int listener=socket(AF_INET,SOCK_STREAM,0);assert(listener>=0);
    struct sockaddr_in addr={.sin_family=AF_INET,.sin_addr.s_addr=htonl(INADDR_LOOPBACK)};
    assert(bind(listener,(struct sockaddr *)&addr,sizeof addr)==0);
    assert(listen(listener,1)==0);
    socklen_t len=sizeof addr;assert(getsockname(listener,(struct sockaddr *)&addr,&len)==0);
    int fd=socket(AF_INET,SOCK_STREAM,0);assert(fd>=0);
    assert(connect(fd,(struct sockaddr *)&addr,sizeof addr)==0);
    int peer=accept(listener,NULL,NULL);assert(peer>=0);close(listener);
    JacCommunications *c=jac_comm_new(line,NULL,NULL);assert(c);
    assert(jac_comm_adopt_tcp(c,fd));
    const char *first="{\"REQ\":";assert(send(peer,first,strlen(first),0)==(ssize_t)strlen(first));
    assert(jac_comm_poll(c));assert(lines==0);assert(jac_comm_rx_active(c));
    const char *last="\"DATETIME\"}\n";assert(send(peer,last,strlen(last),0)==(ssize_t)strlen(last));
    for(int i=0;i<100&&!lines;i++){assert(jac_comm_poll(c));usleep(1000);}
    assert(lines==1&&!strcmp(received,"{\"REQ\":\"DATETIME\"}"));
    const char *reply="{\"REP\":\"DATETIME\"}";
    assert(jac_comm_send(c,reply));assert(!jac_comm_tx_active(c));assert(jac_comm_flush(c,500));assert(jac_comm_tx_active(c));
    char buf[128]={0};size_t used=0;
    while(used<strlen(reply)+1){ssize_t n=recv(peer,buf+used,sizeof buf-used-1,0);assert(n>0);used+=(size_t)n;}
    assert(!strcmp(buf,"{\"REP\":\"DATETIME\"}\n"));
    close(peer);
    for(int i=0;i<100&&jac_comm_connected(c);i++){jac_comm_poll(c);usleep(1000);}
    assert(!jac_comm_connected(c));assert(!jac_comm_send(c,reply));
    jac_comm_free(c);puts("Console TCP transport tests passed");return 0;
}
