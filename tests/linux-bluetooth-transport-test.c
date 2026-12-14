/* JAC - JSON Automation Console | Paul Duke | SPDX-License-Identifier: MIT */
#define _DEFAULT_SOURCE
#include "../libraries/Linux/jac-rfcomm-socket.h"
#include "../consoles/Linux/communications.h"
#include <assert.h>
#include <stddef.h>
#include <stdio.h>
static unsigned lines;
static void line(void *data,const char *s){(void)data;assert(!strcmp(s,"{}"));lines++;}
int main(void){
    struct jac_rfcomm_addr a;
    assert(sizeof a==10 && offsetof(struct jac_rfcomm_addr,channel)==8);
    assert(jac_rfcomm_address(&a,"B8:27:EB:29:93:6F",1)==0);
    const uint8_t expected[]={0x6f,0x93,0x29,0xeb,0x27,0xb8};
    assert(!memcmp(a.address,expected,6)&&a.channel==1);
    assert(jac_rfcomm_address(&a,"B8:27:EB:29:93:6f",30)==0);
    assert(jac_rfcomm_address(&a,"B8:27:EB:29:93:GG",1)<0);
    assert(jac_rfcomm_address(&a,"B8:27:EB:29:93:6F",31)<0);
    assert(jac_rfcomm_address(&a,"",1)<0);
    assert(jac_rfcomm_address(&a,NULL,1)==0);
    int pair[2];assert(socketpair(AF_UNIX,SOCK_STREAM,0,pair)==0);
    JacCommunications *c=jac_comm_new(line,NULL,NULL);assert(c);
    assert(jac_comm_adopt_bluetooth(c,pair[0]));
    assert(write(pair[1],"{}\n",3)==3);assert(jac_comm_poll(c)&&lines==1);assert(jac_comm_rx_active(c));
    assert(jac_comm_send(c,"{}")&&jac_comm_flush(c,500));assert(jac_comm_tx_active(c));
    char b[4]={0};assert(read(pair[1],b,3)==3&&!strcmp(b,"{}\n"));
    close(pair[1]);assert(!jac_comm_poll(c));jac_comm_free(c);
    puts("RFCOMM address and generic socket framing tests passed (no radio)");return 0;
}
