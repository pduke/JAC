/* JAC - JSON Automation Console | Paul Duke | SPDX-License-Identifier: MIT
 * Linux RFCOMM socket ABI, kept local so cross builds need no BlueZ SDK.
 * No protocol or application code depends on these Linux-specific values.
 */
#ifndef JAC_RFCOMM_SOCKET_H
#define JAC_RFCOMM_SOCKET_H
#include <sys/socket.h>
#include <stdint.h>
#include <errno.h>
#include <unistd.h>
#include <string.h>
enum { JAC_RFCOMM_PROTOCOL=3, JAC_BT_SECURITY=4, JAC_BT_SECURITY_MEDIUM=2 };
struct jac_rfcomm_addr { sa_family_t family; uint8_t address[6]; uint8_t channel; };
static inline int jac_rfcomm_address(struct jac_rfcomm_addr *a,const char *text,unsigned channel) {
    memset(a,0,sizeof *a); a->family=AF_BLUETOOTH;
    if(channel<1 || channel>30) {errno=EINVAL;return -1;}
    a->channel=(uint8_t)channel;
    if(!text)return 0;
    if(strlen(text)!=17){errno=EINVAL;return -1;}
    for(unsigned i=0;i<6;i++) {
        unsigned n=0;
        for(unsigned j=0;j<2;j++) {
            unsigned char c=text[i*3+j];
            if(c>='0'&&c<='9')n=n*16+c-'0';
            else if(c>='a'&&c<='f')n=n*16+c-'a'+10;
            else if(c>='A'&&c<='F')n=n*16+c-'A'+10;
            else {errno=EINVAL;return -1;}
        }
        if(i<5 && text[i*3+2]!=':'){errno=EINVAL;return -1;}
        a->address[5-i]=(uint8_t)n;
    }
    return 0;
}
static inline int jac_rfcomm_socket(void) {
    /* BTPROTO_RFCOMM=3, SOL_BLUETOOTH=274, BT_SECURITY=4.
     * Medium security requires encryption on SSP links; not MITM protection. */
    int fd=socket(AF_BLUETOOTH,SOCK_STREAM|SOCK_NONBLOCK|SOCK_CLOEXEC,JAC_RFCOMM_PROTOCOL);
    if(fd<0)return -1;
    const uint8_t security[2]={JAC_BT_SECURITY_MEDIUM,0};
    if(setsockopt(fd,SOL_BLUETOOTH,JAC_BT_SECURITY,security,sizeof security)<0){int e=errno;close(fd);errno=e;return -1;}
    return fd;
}
#endif
