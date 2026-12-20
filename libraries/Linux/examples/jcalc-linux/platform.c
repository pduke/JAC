/* JAC - JSON Automation Console
 * File: platform.c | Description: Runtime Linux hardware and timer information.
 * Author: Paul Duke | SPDX-License-Identifier: MIT
 */
#include "platform.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <sys/utsname.h>
#include <unistd.h>
#include <inttypes.h>

uint64_t timer_ns(void) {
    struct timespec t;
    if (clock_gettime(CLOCK_MONOTONIC, &t)<0) { perror("clock_gettime"); exit(1); }
    return (uint64_t)t.tv_sec*1000000000ULL+(uint64_t)t.tv_nsec;
}
static int read_line(const char *path, char *out, size_t size) {
    FILE *f=fopen(path,"r");
    if (!f) return 0;
    int ok=fgets(out,(int)size,f)!=NULL;
    fclose(f);
    if (ok) out[strcspn(out,"\r\n")]=0;
    return ok && *out;
}
static int field(const char *path, const char *key, char delim, char *out, size_t size) {
    FILE *f=fopen(path,"r");
    if (!f) return 0;
    char line[4096];
    int found=0;
    while (fgets(line,sizeof line,f)) {
        char *v=strchr(line,delim);
        if (!v) continue;
        *v++=0;
        line[strcspn(line,"\r\n")]=0;
        size_t n=strlen(line);
        while(n && (line[n-1]==' ' || line[n-1]=='\t')) line[--n]=0;
        if(strcmp(line,key)) continue;
        v+=strspn(v," \t");
        v[strcspn(v,"\r\n")]=0;
        if (*v=='"' && strlen(v)>1 && v[strlen(v)-1]=='"') { v[strlen(v)-1]=0; ++v; }
        snprintf(out,size,"%s",v); found=1; break;
    }
    fclose(f);
    return found;
}
static int frequency(const char *path,char *out,size_t size) {
    char buf[32];
    if (!read_line(path,buf,sizeof buf)) return 0;
    char *end;
    unsigned long khz=strtoul(buf,&end,10);
    if (*end || !khz) return 0;
    snprintf(out,size,"%.3f MHz",khz/1000.0);
    return 1;
}
static int has_feature(const char *features,const char *name) {
    size_t len=strlen(name);
    const char *p=features;
    while ((p=strstr(p,name))!=NULL) {
        if ((p==features || p[-1]==' ' || p[-1]=='\t') &&
            (p[len]==0 || p[len]==' ' || p[len]=='\t')) return 1;
        p+=len;
    }
    return 0;
}
void platform_read(Platform *p) {
    struct utsname u;
    memset(p,0,sizeof *p);
    if (!read_line("/proc/device-tree/model",p->model,sizeof p->model) &&
        !read_line("/sys/class/dmi/id/product_name",p->model,sizeof p->model))
        strcpy(p->model,"Linux system");
    if (!field("/proc/cpuinfo","model name",':',p->cpu,sizeof p->cpu) &&
        !field("/proc/cpuinfo","Processor",':',p->cpu,sizeof p->cpu)) {
        char part[32];
        if (field("/proc/cpuinfo","CPU part",':',part,sizeof part))
            snprintf(p->cpu,sizeof p->cpu,"CPU part %s",part);
        else strcpy(p->cpu,"Not reported");
    }
    if (uname(&u)==0) snprintf(p->arch,sizeof p->arch,"%.63s",u.machine);
    else strcpy(p->arch,"Unknown");
    if (strncmp(p->model,"Raspberry Pi ",13)==0) {
        const char *name=p->model+10;
        size_t n=strcspn(name,"\r\n");
        const char *model=strstr(name," Model");
        const char *rev=strstr(name," Rev");
        if(model) n=(size_t)(model-name);
        if(rev && (size_t)(rev-name)<n) n=(size_t)(rev-name);
        snprintf(p->title,sizeof p->title,"%.*s",(int)(n<sizeof p->title-1?n:sizeof p->title-1),name);
    } else snprintf(p->title,sizeof p->title,"Linux %.63s",p->arch);
    char features[4096];
    if (field("/proc/cpuinfo","Features",':',features,sizeof features) ||
        field("/proc/cpuinfo","flags",':',features,sizeof features)) {
        if (has_feature(features,"fp") || has_feature(features,"vfp") ||
            has_feature(features,"vfpv3") || has_feature(features,"vfpv4") ||
            has_feature(features,"sse2"))
            strcpy(p->fp,"Hardware FP reported");
        else strcpy(p->fp,"Hardware FP not identified");
    } else strcpy(p->fp,"Hardware FP not reported");
    if (!field("/etc/os-release","PRETTY_NAME",'=',p->os,sizeof p->os)) strcpy(p->os,"Linux");
    if (!frequency("/sys/devices/system/cpu/cpu0/cpufreq/scaling_cur_freq",p->clock,sizeof p->clock)) {
        char mhz[32];
        if (field("/proc/cpuinfo","cpu MHz",':',mhz,sizeof mhz))
            snprintf(p->clock,sizeof p->clock,"%s MHz",mhz);
        else strcpy(p->clock,"Not reported");
    }
    if (!frequency("/sys/devices/system/cpu/cpu0/cpufreq/scaling_max_freq",p->maximum,sizeof p->maximum))
        strcpy(p->maximum,"Not reported");
    long cores=sysconf(_SC_NPROCESSORS_ONLN), pages=sysconf(_SC_PHYS_PAGES), page=sysconf(_SC_PAGESIZE);
    if(cores>0) snprintf(p->cores,sizeof p->cores,"%ld",cores);
    else strcpy(p->cores,"Not reported");
    if(pages>0 && page>0) snprintf(p->ram,sizeof p->ram,"%.0f MiB available to OS",(double)pages*page/1048576.0);
    else strcpy(p->ram,"Not reported");
    struct timespec t;
    if(clock_getres(CLOCK_MONOTONIC,&t)==0)
        snprintf(p->resolution,sizeof p->resolution,"%" PRIu64 " ns",(uint64_t)((uint64_t)t.tv_sec*1000000000ULL+t.tv_nsec));
    else strcpy(p->resolution,"Not reported");
}
