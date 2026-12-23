/* JAC - Paul Duke - MIT. Native Linux host utility, jpic protocol 15. */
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
#include "pic16-profile.h"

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

/* XC16 INHX32: PC address doubled, 3 data bytes + one zero phantom.
 * Last physical row reserved for configuration (approved fixed values only).
 */
enum { ROW24_COUNT=343, ROW24_WORDS=64, CODE24_BYTES=ROW24_COUNT*256,
       HEX24_LIMIT=0x15800, CW2_HEX=0x157f8, CW1_HEX=0x157fc };
static uint8_t hex24[HEX24_LIMIT];
static bool seen24[HEX24_LIMIT],rows24[ROW24_COUNT];
static bool hex_image24(const char *path,unsigned *count) {
    FILE *file=fopen(path,"r");
    if (!file) { perror(path); return false; }
    memset(hex24,0xff,sizeof hex24);
    unsigned line_no=0;
    uint32_t upper=0;
    bool eof=false,ok=false;
    char *line=NULL;
    size_t capacity=0;
    ssize_t got;
    const char *error="invalid PIC24 HEX record";
    while ((got=getline(&line,&capacity,file))>=0) {
        ++line_no;
        size_t len=(size_t)got;
        if (len>529 || memchr(line,0,len)) goto done;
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
        if (kind==4 && size==2 && addr==0)
            upper=((uint32_t)raw[4]*256u+raw[5])<<16;
        else if (kind==1 && size==0 && addr==0) eof=true;
        else if (kind==0 && size && addr+size<=0x10000u) {
            for (unsigned i=0;i<size;++i) {
                uint32_t a=upper+addr+i;
                if (a>=HEX24_LIMIT || (a>=CODE24_BYTES && a<CW2_HEX) || seen24[a]) {
                    error="duplicate, reserved final row or unsupported PIC24 address"; goto done;
                }
                if ((a&3u)==3u && raw[4+i]!=0) { error="nonzero phantom byte"; goto done; }
                seen24[a]=true;
                hex24[a]=raw[4+i];
            }
        } else { error="unsupported record"; goto done; }
    }
    if (ferror(file) || !eof) { error="read error or missing EOF"; goto done; }
    for (unsigned a=0;a<CODE24_BYTES;a+=4) {
        bool any=seen24[a]||seen24[a+1]||seen24[a+2]||seen24[a+3];
        if (!any) continue;
        if (!(seen24[a]&&seen24[a+1]&&seen24[a+2]&&seen24[a+3])) {
            error="incomplete PIC24 instruction word"; goto done;
        }
        if (hex24[a]!=255 || hex24[a+1]!=255 || hex24[a+2]!=255) rows24[a/256u]=true;
    }
    if (!(seen24[0]&&seen24[4]) ||
        (hex24[0]==255 && hex24[1]==255 && hex24[2]==255) ||
        (hex24[4]==255 && hex24[5]==255 && hex24[6]==255)) {
        error="missing reset vector"; goto done;
    }
    /* Only effective low 16 bits are programmable. Permit compiler's
       padding byte 0 or FF in the unimplemented high byte. */
    if (!seen24[CW1_HEX] || !seen24[CW1_HEX+1] ||
        !seen24[CW2_HEX] || !seen24[CW2_HEX+1] ||
        hex24[CW1_HEX]!=0x7f || hex24[CW1_HEX+1]!=0x3f ||
        hex24[CW2_HEX]!=0xff || hex24[CW2_HEX+1]!=0x79 ||
        (hex24[CW1_HEX+2]!=0 && hex24[CW1_HEX+2]!=255) ||
        (hex24[CW2_HEX+2]!=0 && hex24[CW2_HEX+2]!=255)) {
        error="missing or unsupported PIC24 configuration"; goto done;
    }
    *count=0;
    for (unsigned i=0;i<ROW24_COUNT;++i) if (rows24[i]) ++*count;
    ok=*count!=0;
done:
    if (!ok) fprintf(stderr,"%s:%u: %s\n",path,line_no,error);
    free(line);
    fclose(file);
    return ok;
}
static uint8_t config16[10];
static bool rows16[PIC16_ROWS];
static bool hex_image16(const char *path,unsigned *count) {
    FILE *file=fopen(path,"r");
    if (!file) { perror(path); return false; }
    memset(image,0xff,sizeof image);
    for (unsigned a=1;a<PIC16_WORDS*2u;a+=2) image[a]=0x3f;
    unsigned line_no=0;
    uint32_t upper=0;
    bool eof=false,ok=false;
    char *line=NULL;
    size_t capacity=0;
    ssize_t got;
    const char *error="invalid PIC16 HEX record";
    while ((got=getline(&line,&capacity,file))>=0) {
        ++line_no;
        size_t len=(size_t)got;
        if (len>529 || memchr(line,0,len)) goto done;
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
        if (kind==4 && size==2 && addr==0)
            upper=((uint32_t)raw[4]*256u+raw[5])<<16;
        else if (kind==1 && size==0 && addr==0) eof=true;
        else if (kind==0 && size && addr+size<=0x10000u) {
            for (unsigned i=0;i<size;++i) {
                uint32_t a=upper+addr+i;
                if (a<PIC16_WORDS*2u) {
                    if (seen[a]) { error="duplicate flash byte"; goto done; }
                    seen[a]=true; image[a]=raw[4+i];
                } else if (a>=0x1000eu && a<0x10018u) {
                    unsigned j=a-0x1000eu;
                    if (config_seen[j]) { error="duplicate configuration byte"; goto done; }
                    config_seen[j]=true; config16[j]=raw[4+i];
                } else { error="unsupported PIC16 HEX address"; goto done; }
            }
        } else { error="unsupported record"; goto done; }
    }
    if (ferror(file) || !eof) { error="read error or missing EOF"; goto done; }
    for (unsigned a=0;a<PIC16_WORDS*2u;a+=2) {
        if (seen[a]!=seen[a+1]) { error="incomplete PIC16 word"; goto done; }
        if (!seen[a]) continue;
        if (image[a+1]>0x3f) { error="invalid 14-bit flash word"; goto done; }
        if (image[a]!=0xff || image[a+1]!=0x3f) rows16[a/64u]=true;
    }
    if (!seen[0] || (image[0]==0xff && image[1]==0x3f)) {
        error="missing reset vector"; goto done;
    }
    for (unsigned i=0;i<5;++i) {
        unsigned j=2*i;
        if (config_seen[j]!=config_seen[j+1]) { error="incomplete configuration word"; goto done; }
        if (!config_seen[j]) {
            if (pic16_profile[i]!=0x3fff) { error="missing required PIC16 configuration"; goto done; }
        } else if (((unsigned)config16[j]|((unsigned)config16[j+1]<<8))!=pic16_profile[i]) {
            error="unsupported PIC16 configuration"; goto done;
        }
    }
    *count=0;
    for (unsigned i=0;i<PIC16_ROWS;++i) if (rows16[i]) ++*count;
    ok=*count!=0;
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
            if (strcmp(line,"OK page") && strcmp(line,"OK row24") && strcmp(line,"OK row16")) { puts(line); fflush(stdout); }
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
static bool upload24(int fd,unsigned count,bool erase) {
    if (!request(fd,"load-pic24","OK load-pic24",10)) return false;
    const char digits[]="0123456789abcdef";
    for (unsigned p=0;p<ROW24_COUNT;++p) if (rows24[p]) {
        char cmd[400];
        int len=snprintf(cmd,sizeof cmd,"row24 %06X ",p*128u);
        if (len!=13) return false;
        for (unsigned i=0;i<ROW24_WORDS;++i) {
            const uint8_t *word=hex24+p*256u+i*4u;
            for (unsigned b=0;b<3;++b) {
                uint8_t v=word[2-b];
                cmd[len+6*i+2*b]=digits[v>>4];
                cmd[len+6*i+2*b+1]=digits[v&15];
            }
        }
        cmd[len+6*ROW24_WORDS]=0;
        if (!request(fd,cmd,"OK row24",10)) return false;
    }
    puts(erase?"PIC24 image staged; replacing user flash, preserving calibration space":"PIC24 image staged; guarded blank-row programming (no erase), approved configuration last");
    fflush(stdout);
    return request(fd,erase?"commit24-erase":"commit24","OK PIC24 image",60+count*4);
}
static bool upload16(int fd,unsigned count,bool erase) {
    char start[32];
    snprintf(start,sizeof start,"load-pic16 %04X",count);
    if (!request(fd,start,"OK load-pic16",10)) return false;
    const char digits[]="0123456789abcdef";
    for (unsigned row=0;row<PIC16_ROWS;++row) if (rows16[row]) {
        char cmd[140];
        int len=snprintf(cmd,sizeof cmd,"row16 %04X ",row*PIC16_ROW_WORDS);
        if (len!=11) return false;
        for (unsigned i=0;i<PIC16_ROW_WORDS;++i) {
            unsigned a=row*64+i*2;
            uint16_t v=image[a]|((uint16_t)image[a+1]<<8);
            for (unsigned j=0;j<4;++j) cmd[len+4*i+j]=digits[(v>>(12-4*j))&15];
        }
        cmd[len+4*PIC16_ROW_WORDS]=0;
        if (!request(fd,cmd,"OK row16",10)) return false;
    }
    puts(erase?"PIC16 image staged; replacing program flash only":"PIC16 image staged; guarded blank-row programming");
    fflush(stdout);
    return request(fd,erase?"commit16-erase":"commit16","OK PIC16 image",60+count);
}
static void usage(FILE *out) {
    fprintf(out,"jpicdude 0.14 - JAC native PIC programming utility\n"
        "Usage: jpicdude [-p pic16f18446|pic18f27q43|pic24fj64ga002] -P port [operation]\n"
        "  --id             identify (default)\n"
        "  --inspect        inspect configuration, geometry and flash samples\n"
        "  --led            test programmer RGB LED\n"
        "  --pins           meter test, REMOVE target chip first\n"
        "  --selftest       destructive blank-page diagnostic (factory config only)\n"
        "  -w file.hex      guarded program/verify without erase\n"
        "  --erase          with -w: explicitly erase user flash before programming\n"
        "                   PIC18 preserves EEPROM/ID/config; PIC24 preserves factory calibration\n"
        "  --full-verify    with --erase: diagnostic blank, word and full flash verification\n"
        "  --version        show version\n");
}
int main(int argc,char **argv) {
    enum { ID, INSPECT, LED, SELFTEST, WRITE, PINS } mode=ID;
    bool selected=false,erase=false,full=false;
    const char *port=NULL,*part="pic18f27q43",*file=NULL;
    static const struct option opts[]={
        {"id",no_argument,NULL,1000},{"inspect",no_argument,NULL,1001},
        {"led",no_argument,NULL,1002},{"selftest",no_argument,NULL,1003},
        {"full-verify",no_argument,NULL,1006},{"erase",no_argument,NULL,1004},{"help",no_argument,NULL,'h'},
        {"pins",no_argument,NULL,1007},{"version",no_argument,NULL,1005},{NULL,0,NULL,0}
    };
    int opt;
    while ((opt=getopt_long(argc,argv,"p:P:w:h",opts,NULL))!=-1) {
        switch (opt) {
        case 'h': usage(stdout); return 0;
        case 1005: puts("jpicdude 0.14 (JAC 1.0 development)"); return 0;
        case 'p': part=optarg; break;
        case 'P': port=optarg; break;
        case 1004: erase=true; break;
        case 1007: if (selected) goto invalid; selected=true; mode=PINS; break;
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
    bool pic24=!strcmp(part,"pic24fj64ga002");
    bool pic16=!strcmp(part,"pic16f18446");
    if (optind!=argc || !port || (!pic16 && !pic24 && strcmp(part,"pic18f27q43")) ||
        ((pic24 || pic16) && full) || (erase && mode!=WRITE) ||
        (full && !erase)) goto invalid;
    unsigned count=0;
    if (mode==WRITE) {
        if (!(pic16?hex_image16(file,&count):pic24?hex_image24(file,&count):hex_image(file,&count))) return 1;
        printf(pic16?"Validated %u PIC16 flash rows, fixed safe configuration\n":pic24?"Validated %u PIC24 flash rows, fixed safe configuration\n":"Validated %u flash pages, fixed safe configuration\n",count);
        fflush(stdout);
    }
    int fd=serial_open(port);
    if (fd<0) return 1;
    bool ok;
    switch (mode) {
    case WRITE: ok=pic16?upload16(fd,count,erase):pic24?upload24(fd,count,erase):upload(fd,count,erase,full); break;
    case INSPECT: ok=pic16?request(fd,"inspect-pic16","OK PIC16 inspection",10):
                            pic24?request(fd,"inspect-pic24","OK PIC24 inspection",10):
                            request(fd,"inspect","OK inspection",10); break;
    case LED: ok=request(fd,"led","LED all",10); break;
    case PINS: ok=request(fd,"pins","OK pin diagnostic",90); break;
    case SELFTEST: ok=pic16?request(fd,"test-pic16-blank-row","OK PIC16 flash selftest",20):
                             pic24?request(fd,"test-pic24-blank-page","OK PIC24 flash selftest",30):
                             request(fd,"test-blank-page","OK flash selftest",20); break;
    default: ok=pic16?request(fd,"id-pic16","OK PIC16F18446",10):
                      pic24?request(fd,"id-pic24","OK PIC24FJ64GA002",10):
                      request(fd,"id","OK PIC18F27Q43",10); break;
    }
    close(fd);
    return ok?0:1;
invalid:
    usage(stderr); return 2;
}
