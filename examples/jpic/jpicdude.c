/* JAC - Paul Duke - MIT. Native Linux host utility, jpic protocol 10. */
#define _POSIX_C_SOURCE 200809L
#include <errno.h>
#include <fcntl.h>
#include <getopt.h>
#include <poll.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <termios.h>
#include <time.h>
#include <unistd.h>

enum { FLASH_SIZE=0x20000, PAGE_SIZE=256, PAGE_COUNT=FLASH_SIZE/PAGE_SIZE };
static uint8_t image[FLASH_SIZE];
static bool seen[FLASH_SIZE], pages[PAGE_COUNT], config_seen[10];
static const uint8_t config[10]={0x8c,0xff,0xff,0xff,0x9f,0xff,0xff,0xff,0xff,0xff};

static int nibble(char c) {
    if (c>='0' && c<='9') return c-'0';
    if (c>='a' && c<='f') return c-'a'+10;
    if (c>='A' && c<='F') return c-'A'+10;
    return -1;
}
static bool hex_image(const char *path,unsigned *count) {
    FILE *file=fopen(path,"r");
    if (!file) { perror(path); return false; }
    memset(image,0xff,sizeof image);
    unsigned line_no=0;
    uint32_t upper=0;
    bool eof=false,ok=false;
    char *line=NULL;
    size_t capacity=0;
    ssize_t got;
    const char *error="invalid HEX record";
    while ((got=getline(&line,&capacity,file))>=0) {
        ++line_no;
        size_t len=(size_t)got;
        if (len>529 || memchr(line,0,len)) { error="invalid or oversized record"; goto done; }
        while (len && (line[len-1]=='\r' || line[len-1]=='\n' || line[len-1]==' ' || line[len-1]=='\t')) line[--len]=0;
        const char *s=line;
        while (*s==' ' || *s=='\t') { ++s; --len; }
        if (!len) continue;
        if (eof || *s!=':' || len<11 || !(len&1u) || len>521) goto done;
        uint8_t raw[260];
        unsigned bytes=(unsigned)(len-1)/2,sum=0;
        for (unsigned i=0;i<bytes;++i) {
            int a=nibble(s[1+2*i]), b=nibble(s[2+2*i]);
            if (a<0 || b<0) goto done;
            raw[i]=(uint8_t)(a*16+b); sum+=raw[i];
        }
        unsigned size=raw[0],addr=(unsigned)raw[1]*256u+raw[2],kind=raw[3];
        if (bytes!=size+5 || (sum&255u)) { error="length or checksum"; goto done; }
        if (kind==4 && size==2 && addr==0) {
            upper=((uint32_t)raw[4]*256u+raw[5])<<16;
        } else if (kind==1 && size==0 && addr==0) {
            eof=true;
        } else if (kind==0 && size && addr+size<=0x10000u) {
            for (unsigned i=0;i<size;++i) {
                uint32_t absolute=upper+addr+i;
                uint8_t value=raw[4+i];
                if (absolute<FLASH_SIZE) {
                    if (seen[absolute]) { error="duplicate flash address"; goto done; }
                    seen[absolute]=true;
                    image[absolute]=value;
                    pages[absolute/PAGE_SIZE]=true;
                } else if (absolute>=0x300000u && absolute<0x30000au) {
                    unsigned j=absolute-0x300000u;
                    if (config_seen[j] || value!=config[j]) {
                        error="duplicate or unsupported configuration byte"; goto done;
                    }
                    config_seen[j]=true;
                } else { error="unsupported target address"; goto done; }
            }
        } else { error="unsupported record type or format"; goto done; }
    }
    if (ferror(file)) { error="HEX read error"; goto done; }
    if (!eof) { error="missing EOF"; goto done; }
    if (!config_seen[0] || !config_seen[4]) { error="required configuration bytes missing"; goto done; }
    if (!seen[0] || !seen[1] || !seen[2] || !seen[3] ||
        (image[0]==255 && image[1]==255) || (image[2]==255 && image[3]==255)) {
        error="missing reset vector"; goto done;
    }
    *count=0;
    for (unsigned i=0;i<PAGE_COUNT;++i) if (pages[i]) ++*count;
    ok=true;
done:
    if (!ok) fprintf(stderr,"%s:%u: %s\n",path,line_no,error);
    free(line);
    fclose(file);
    return ok;
}

static int64_t now_ms(void) {
    struct timespec ts;
    if (clock_gettime(CLOCK_MONOTONIC,&ts)<0) { perror("clock_gettime"); exit(1); }
    return (int64_t)ts.tv_sec*1000+ts.tv_nsec/1000000;
}
static bool ready(int fd,short events,int64_t deadline) {
    for (;;) {
        int64_t left=deadline-now_ms();
        if (left<=0) { errno=ETIMEDOUT; return false; }
        struct pollfd p={fd,events,0};
        int rc=poll(&p,1,(int)left);
        if (rc<0 && errno==EINTR) continue;
        if (rc<0) return false;
        if (!rc) { errno=ETIMEDOUT; return false; }
        if (p.revents&events) return true;
        errno=EIO; return false;
    }
}
static int serial_open(const char *path) {
    int fd=open(path,O_RDWR|O_NOCTTY|O_NONBLOCK);
    if (fd<0) { perror(path); return -1; }
    struct termios t;
    if (tcgetattr(fd,&t)<0) goto error;
    t.c_iflag=0; t.c_oflag=0; t.c_lflag=0;
    t.c_cflag=CS8|CREAD|CLOCAL;
    t.c_cc[VMIN]=0; t.c_cc[VTIME]=0;
    if (cfsetispeed(&t,B115200)<0 || cfsetospeed(&t,B115200)<0 ||
        tcsetattr(fd,TCSANOW,&t)<0) goto error;
    struct timespec d={0,200000000};
    while (nanosleep(&d,&d)<0 && errno==EINTR) {}
    if (tcflush(fd,TCIFLUSH)<0) goto error;
    return fd;
error:
    perror("serial setup"); close(fd); return -1;
}
static bool send_all(int fd,const char *s) {
    size_t left=strlen(s);
    int64_t deadline=now_ms()+5000;
    while (left) {
        if (!ready(fd,POLLOUT,deadline)) return false;
        ssize_t n=write(fd,s,left);
        if (n<0 && (errno==EINTR || errno==EAGAIN)) continue;
        if (n<=0) { if (!n) errno=EIO; return false; }
        left-=(size_t)n; s+=n;
    }
    return true;
}
/* Read complete lines. Success requires the exact expected response and END.
 * Never retry an operation after an error or timeout. */
static bool request(int fd,const char *cmd,const char *expected,unsigned seconds) {
    if (!send_all(fd,cmd) || !send_all(fd,"\n")) { perror("serial write"); return false; }
    int64_t deadline=now_ms()+(int64_t)seconds*1000;
    char line[1025];
    size_t n=0;
    bool good=false;
    while (ready(fd,POLLIN,deadline)) {
        char c;
        ssize_t r=read(fd,&c,1);
        if (r<0 && (errno==EINTR || errno==EAGAIN)) continue;
        if (r<0) { perror("serial read"); return false; }
        if (!r) { errno=EIO; break; }
        if (c=='\r') continue;
        if (c=='\n') {
            line[n]=0;
            if (!strcmp(line,"END")) {
                if (!good) fprintf(stderr,"ERROR missing success response\n");
                return good;
            }
            if (strcmp(line,"OK page")) { puts(line); fflush(stdout); }
            if (!strncmp(line,"ERROR",5)) return false;
            if (!strcmp(line,expected)) good=true;
            n=0;
        } else if (n<sizeof line-1 && c!=0) line[n++]=c;
        else { fprintf(stderr,"ERROR invalid/oversize serial response\n"); return false; }
    }
    perror("serial response (no automatic retry)"); return false;
}
static bool upload(int fd,unsigned count,bool erase,bool full) {
    if (!request(fd,"load-heartbeat","OK load",10)) return false;
    const char digits[]="0123456789abcdef";
    for (unsigned p=0;p<PAGE_COUNT;++p) if (pages[p]) {
        char cmd[525];
        int len=snprintf(cmd,sizeof cmd,"page %06X ",p*PAGE_SIZE);
        if (len!=12) return false;
        for (unsigned i=0;i<PAGE_SIZE;++i) {
            uint8_t b=image[p*PAGE_SIZE+i];
            cmd[len+2*i]=digits[b>>4];
            cmd[len+2*i+1]=digits[b&15];
        }
        cmd[len+512]=0;
        if (!request(fd,cmd,"OK page",10)) return false;
    }
    puts(erase?"Image staged; replacing all program flash (EEPROM/config/ID preserved)":
               "Image staged; programming and verifying (no erase)");
    fflush(stdout);
    unsigned timeout=count*6;
    if (erase && full) timeout+=300;
    else if (timeout<60) timeout=60;
    return request(fd,erase?(full?"commit-erase-pfm":"commit-erase-pages"):"commit-heartbeat","OK image",timeout);
}
static void usage(FILE *out) {
    fprintf(out,"jpicdude 0.3 - JAC native PIC programming utility\n"
        "Usage: jpicdude [-p pic18f27q43] -P port [operation]\n"
        "  --id             identify (default)\n"
        "  --inspect        inspect configuration, geometry and flash samples\n"
        "  --led            test programmer RGB LED\n"
        "  --selftest       destructive blank final-page test (factory config only)\n"
        "  -w file.hex      guarded program/verify without erase\n"
        "  --erase          with -w: explicitly erase ALL PFM before programming\n"
        "                   (requires existing approved config; preserves EEPROM/ID/config)\n"
        "  --full-verify    with --erase: diagnostic blank, word and full flash verification\n"
        "  --version        show version\n");
}
int main(int argc,char **argv) {
    enum { ID, INSPECT, LED, SELFTEST, WRITE } mode=ID;
    bool selected=false,erase=false,full=false;
    const char *port=NULL,*part="pic18f27q43",*file=NULL;
    static const struct option opts[]={
        {"id",no_argument,NULL,1000},{"inspect",no_argument,NULL,1001},
        {"led",no_argument,NULL,1002},{"selftest",no_argument,NULL,1003},
        {"full-verify",no_argument,NULL,1006},{"erase",no_argument,NULL,1004},{"help",no_argument,NULL,'h'},
        {"version",no_argument,NULL,1005},{NULL,0,NULL,0}
    };
    int opt;
    while ((opt=getopt_long(argc,argv,"p:P:w:h",opts,NULL))!=-1) {
        switch (opt) {
        case 'h': usage(stdout); return 0;
        case 1005: puts("jpicdude 0.3 (JAC 1.0 development)"); return 0;
        case 'p': part=optarg; break;
        case 'P': port=optarg; break;
        case 1004: erase=true; break;
        case 1006: full=true; break;
        case 1000: case 1001: case 1002: case 1003: case 'w':
            if (selected) goto invalid;
            selected=true;
            if (opt=='w') { mode=WRITE; file=optarg; }
            else mode=opt-1000;
            break;
        default: goto invalid;
        }
    }
    if (optind!=argc || !port || strcmp(part,"pic18f27q43") || (erase && mode!=WRITE) || (full && !erase)) goto invalid;
    unsigned count=0;
    if (mode==WRITE) {
        if (!hex_image(file,&count)) return 1;
        printf("Validated %u flash pages, fixed safe configuration\n",count);
        fflush(stdout);
    }
    int fd=serial_open(port);
    if (fd<0) return 1;
    bool ok;
    switch (mode) {
    case WRITE: ok=upload(fd,count,erase,full); break;
    case INSPECT: ok=request(fd,"inspect","OK inspection",10); break;
    case LED: ok=request(fd,"led","LED all",10); break;
    case SELFTEST: ok=request(fd,"test-blank-page","OK flash selftest",20); break;
    default: ok=request(fd,"id","OK PIC18F27Q43",10); break;
    }
    close(fd);
    return ok?0:1;
invalid:
    usage(stderr); return 2;
}
