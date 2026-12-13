/* JAC - JSON Automation Console | Paul Duke | SPDX-License-Identifier: MIT
 * BlueZ owns the SPP listener. The helper passes connected RFCOMM sockets
 * over a private inherited Unix socket; the data path remains native C. */
#define _GNU_SOURCE
#include "jac-spp.h"
#include "jac-linux-stream.h"
#include "jac-serial.h"
#include <sys/socket.h>
#include <sys/wait.h>
#include <sys/prctl.h>
#include <poll.h>
#include <fcntl.h>
#include <signal.h>
#include <errno.h>
#include <limits.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <time.h>
static int control=-1, adopted;
static pid_t child=-1;
static void stop_helper(void) {
    if(control>=0) {close(control);control=-1;}
    if(child>0) {
        /* Let the helper restore adapter settings and unregister its agent. */
        int status;pid_t r=0;
        for(unsigned i=0;i<100;i++) {
            r=waitpid(child,&status,WNOHANG);
            if(r!=0 && !(r<0&&errno==EINTR))break;
            const struct timespec delay={0,20000000};nanosleep(&delay,NULL);
        }
        if(r==0 || (r<0&&errno==EINTR)) {
            kill(child,SIGTERM);
            for(unsigned i=0;i<50;i++) {
                r=waitpid(child,&status,WNOHANG);
                if(r!=0 && !(r<0&&errno==EINTR))break;
                const struct timespec delay={0,20000000};nanosleep(&delay,NULL);
            }
            if(r==0 || (r<0&&errno==EINTR)) {
                kill(child,SIGKILL);while(waitpid(child,&status,0)<0&&errno==EINTR){}
            }
        }
        child=-1;
    }
    adopted=0;
}
static int helper_path(char *path,size_t size) {
    const char *override=getenv("JAC_SPP_HELPER");
    if(override&&*override) {
        if(strlen(override)>=size){errno=ENAMETOOLONG;return -1;}
        strcpy(path,override);return 0;
    }
    ssize_t n=readlink("/proc/self/exe",path,size-1);
    if(n<0)return -1;
    if((size_t)n>=size-1){errno=ENAMETOOLONG;return -1;}
    path[n]=0;char *slash=strrchr(path,'/');
    if(!slash){errno=ENOENT;return -1;}
    const char name[]="jac-spp-helper.py";
    if((size_t)(slash+1-path)+sizeof name>size){errno=ENAMETOOLONG;return -1;}
    memcpy(slash+1,name,sizeof name);
    if(access(path,R_OK)==0)return 0;
    const char installed[]="/usr/libexec/jac/jac-spp-helper.py";
    if(sizeof installed>size){errno=ENAMETOOLONG;return -1;}
    memcpy(path,installed,sizeof installed);return 0;
}
int jac_spp_open(void) {
    if(control>=0||child>0||jac_linux_stream_busy()){errno=EBUSY;return -1;}
    char path[PATH_MAX];if(helper_path(path,sizeof path)<0)return -1;
    if(access(path,R_OK)<0){fprintf(stderr,"SPP helper not found: %s\n",path);return -1;}
    int sv[2];if(socketpair(AF_UNIX,SOCK_SEQPACKET|SOCK_CLOEXEC,0,sv)<0)return -1;
    pid_t parent=getpid();child=fork();
    if(child<0){int e=errno;close(sv[0]);close(sv[1]);errno=e;return -1;}
    if(child==0) {
        close(sv[0]);
        if(prctl(PR_SET_PDEATHSIG,SIGTERM)<0||getppid()!=parent)_exit(126);
        if(dup2(sv[1],3)<0||fcntl(3,F_SETFD,0)<0)_exit(126);
        if(sv[1]!=3)close(sv[1]);
        execl("/usr/bin/python3","python3",path,"3",(char *)NULL);
        perror("SPP helper");_exit(127);
    }
    close(sv[1]);control=sv[0];
    struct pollfd p={control,POLLIN,0};int r=poll(&p,1,15000);char status=0;
    if(r>0 && recv(control,&status,1,0)==1 && status=='R') {
        int flags=fcntl(control,F_GETFL,0);
        if(flags>=0&&fcntl(control,F_SETFL,flags|O_NONBLOCK)==0)return 0;
    }
    int error=r==0?ETIMEDOUT:EIO;stop_helper();errno=error;return -1;
}
static void helper_lost(void) {
    fprintf(stderr,"Bluetooth SPP service stopped; application remains running\n");
    jac_serial_close();
    if(control>=0){close(control);control=-1;}
    if(child>0)kill(child,SIGTERM);
    adopted=0;
}
static int clear_peer(void) {
    if(send(control,"X",1,MSG_NOSIGNAL)==1){adopted=0;return 0;}
    if(errno==EAGAIN||errno==EWOULDBLOCK||errno==EINTR)return 0;
    helper_lost();return -1;
}
int jac_spp_poll(void) {
    if(control<0){
        if(child>0){int status;pid_t r=waitpid(child,&status,WNOHANG);if(r==child||(r<0&&errno==ECHILD))child=-1;}
        return 0;
    }
    if(adopted&&!jac_linux_stream_busy()) {if(clear_peer()<0)return 0;}
    char command;struct iovec iov={&command,1};
    union {struct cmsghdr align;unsigned char bytes[CMSG_SPACE(sizeof(int)*4)];} ancillary;
    struct msghdr msg={0};msg.msg_iov=&iov;msg.msg_iovlen=1;
    msg.msg_control=ancillary.bytes;msg.msg_controllen=sizeof ancillary.bytes;
    ssize_t n=recvmsg(control,&msg,MSG_CMSG_CLOEXEC);
    if(n<0 && (errno==EAGAIN||errno==EWOULDBLOCK||errno==EINTR))return 0;
    if(n<=0){helper_lost();return 0;}
    int fd=-1;unsigned count=0;
    for(struct cmsghdr *c=CMSG_FIRSTHDR(&msg);c;c=CMSG_NXTHDR(&msg,c)) {
        if(c->cmsg_level==SOL_SOCKET&&c->cmsg_type==SCM_RIGHTS&&c->cmsg_len>=CMSG_LEN(0)) {
            size_t len=(c->cmsg_len-CMSG_LEN(0))/sizeof(int);
            for(size_t i=0;i<len;i++) {int got;memcpy(&got,(char *)CMSG_DATA(c)+i*sizeof got,sizeof got);if(count++==0)fd=got;else close(got);}
        }
    }
    if(msg.msg_flags&(MSG_TRUNC|MSG_CTRUNC)||count>1||command=='E') {
        if(fd>=0)close(fd);
        helper_lost();return 0;
    }
    if(command=='D'&&fd<0) {jac_serial_close();if(adopted)clear_peer();return 0;}
    if(command=='C'&&fd>=0&&!jac_linux_stream_busy()&&!adopted) {
        int flags=fcntl(fd,F_GETFL,0);
        if(flags>=0&&fcntl(fd,F_SETFL,flags|O_NONBLOCK)==0) {
            adopted=1;
            if(jac_linux_stream_adopt_socket(fd)==0)return 1;
            fd=-1; /* adoption consumes fd on failure */
        }
        if(fd>=0)close(fd);
        adopted=1;clear_peer();return 0;
    }
    if(fd>=0)close(fd);
    /* Unexpected protocol messages must not be confused with JAC data. */
    helper_lost();return 0;
}
void jac_spp_close(void){jac_serial_close();stop_helper();}
