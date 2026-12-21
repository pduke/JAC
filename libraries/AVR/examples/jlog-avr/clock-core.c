/*
 * JAC - JSON Automation Console
 * File: clock-core.c
 * Description: Portable RTC calendar decoding and display frame generation.
 * Author: Paul Duke
 * Created: 2026-12-20
 * SPDX-License-Identifier: MIT
 */
#include "clock-core.h"

static bool bcd(uint8_t value, uint8_t min, uint8_t max, uint8_t *out)
{
    uint8_t hi=value>>4, lo=value&15u;
    if (hi>9 || lo>9) return false;
    uint8_t n=(uint8_t)(hi*10u+lo);
    if (n<min || n>max) return false;
    *out=n;
    return true;
}

static uint8_t month_days(uint16_t year, uint8_t month)
{
    if (month==2) return (year%4u==0 && (year%100u!=0 || year%400u==0))?29:28;
    return (month==4 || month==6 || month==9 || month==11)?30:31;
}

bool clock_decode(const uint8_t raw[JCLOCK_RTC_BYTES], ClockTime *time)
{
    ClockTime t;
    uint8_t year;
    if (!bcd(raw[0],0,59,&t.second) || !bcd(raw[1],0,59,&t.minute) ||
        (raw[2]&0x80u) || raw[3]<1 || raw[3]>7 ||
        !bcd(raw[4],1,31,&t.day) ||
        !bcd(raw[5]&0x7Fu,1,12,&t.month) ||
        !bcd(raw[6],0,99,&year)) return false;
    if (raw[2]&0x40u) {
        uint8_t h;
        if (!bcd(raw[2]&0x1Fu,1,12,&h)) return false;
        t.hour=(uint8_t)(h%12u+((raw[2]&0x20u)?12u:0u));
    } else if (!bcd(raw[2],0,23,&t.hour)) return false;
    t.weekday=raw[3];
    t.year=(uint16_t)(2000u+year+((raw[5]&0x80u)?100u:0u));
    if (t.day>month_days(t.year,t.month)) return false;
    *time=t;
    return true;
}

static uint8_t to_bcd(uint8_t n) { return (uint8_t)((n/10u)<<4 | n%10u); }

bool clock_encode(const ClockTime *t, uint8_t frame[8])
{
    if (t->year<2000 || t->year>2099 || t->month<1 || t->month>12 ||
        t->day<1 || t->day>month_days(t->year,t->month) || t->hour>23 ||
        t->minute>59 || t->second>59 || t->weekday<1 || t->weekday>7) return false;
    /* 2000-01-01 was Saturday (ISO weekday 6). */
    uint16_t y=t->year-2000u;
    uint16_t days=(uint16_t)(365u*y+(y+3u)/4u+t->day-1u);
    for (uint8_t m=1;m<t->month;++m) days+=month_days(t->year,m);
    if ((days+5u)%7u+1u!=t->weekday) return false;
    frame[0]=0; frame[1]=to_bcd(t->second); frame[2]=to_bcd(t->minute);
    frame[3]=to_bcd(t->hour); frame[4]=t->weekday; frame[5]=to_bcd(t->day);
    frame[6]=to_bcd(t->month); frame[7]=to_bcd((uint8_t)y);
    return true;
}

bool clock_matches(const ClockTime *requested, const ClockTime *actual)
{
    ClockTime t=*requested;
    for (uint8_t i=0;i<=2;++i) {
        if (t.year==actual->year && t.month==actual->month && t.day==actual->day &&
            t.hour==actual->hour && t.minute==actual->minute && t.second==actual->second &&
            t.weekday==actual->weekday) return true;
        if (++t.second<60) continue;
        t.second=0; if (++t.minute<60) continue;
        t.minute=0; if (++t.hour<24) continue;
        t.hour=0; t.weekday=(uint8_t)(t.weekday%7u+1u);
        if (++t.day<=month_days(t.year,t.month)) continue;
        t.day=1; if (++t.month<=12) continue;
        t.month=1; ++t.year;
    }
    return false;
}

static void two(uint8_t n, char *p)
{
    p[0]=(char)('0'+n/10u);
    p[1]=(char)('0'+n%10u);
}
void clock_settings_default(ClockSettings *s)
{
    s->day_start=420; s->night_start=1320;
    s->day_level=80; s->night_level=20; s->led_level=JCLOCK_LED_DEFAULT; s->led_night_level=JCLOCK_LED_NIGHT_DEFAULT;
    s->automatic=true; s->twelve_hour=false;
}
static uint8_t settings_crc(const uint8_t *p)
{
    uint8_t crc=0;
    for (uint8_t i=0;i<JCLOCK_SETTINGS_BYTES-1;++i) {
        crc^=p[i];
        for (uint8_t b=0;b<8;++b) crc=(uint8_t)((crc<<1)^((crc&0x80u)?7u:0));
    }
    return crc;
}
bool clock_settings_encode(const ClockSettings *s, uint8_t r[JCLOCK_SETTINGS_BYTES])
{
    if (s->day_start>=1440 || s->night_start>=1440 || s->day_start==s->night_start ||
        s->day_level>100 || s->night_level>100 || s->led_level<1 || s->led_level>100 ||
        s->led_night_level<1 || s->led_night_level>100) return false;
    r[0]=JCLOCK_SETTINGS_MAGIC; r[1]=3;
    r[2]=(s->automatic?1u:0u)|(s->twelve_hour?2u:0u)|((s->led_night_level&63u)<<2);
    r[3]=(uint8_t)s->day_start; r[4]=(uint8_t)((s->day_start>>8)|((s->led_level&31u)<<3));
    r[5]=(uint8_t)s->night_start; r[6]=(uint8_t)((s->night_start>>8)|((s->led_level>>5)<<3)|((s->led_night_level>>6)<<5));
    r[7]=s->day_level; r[8]=s->night_level; r[9]=settings_crc(r);
    return true;
}
bool clock_settings_decode(const uint8_t r[JCLOCK_SETTINGS_BYTES], ClockSettings *s)
{
    if (r[0]!=JCLOCK_SETTINGS_MAGIC || (r[1]<1 || r[1]>3) || (r[1]<3 && (r[2]&~3u)) || settings_crc(r)!=r[9]) return false;
    ClockSettings t;
    t.day_start=(uint16_t)r[3]|((uint16_t)(r[4]&7u)<<8);
    t.night_start=(uint16_t)r[5]|((uint16_t)(r[6]&7u)<<8);
    if (r[1]==1 && ((r[4]|r[6])&0xF8u)) return false;
    if (r[1]==2 && (r[6]&0xE0u)) return false;
    if (r[1]==3 && (r[6]&0xC0u)) return false;
    t.led_level=r[1]==1?JCLOCK_LED_DEFAULT:(uint8_t)((r[4]>>3)|((r[6]&0x18u)<<2));
    t.led_night_level=r[1]<3?JCLOCK_LED_NIGHT_DEFAULT:(uint8_t)((r[2]>>2)|((r[6]&0x20u)<<1));
    t.day_level=r[7]; t.night_level=r[8]; t.automatic=(r[2]&1u)!=0; t.twelve_hour=(r[2]&2u)!=0;
    uint8_t check[JCLOCK_SETTINGS_BYTES];
    if (!clock_settings_encode(&t,check)) return false;
    *s=t; return true;
}
bool clock_parse_hhmm(const char *p, uint16_t *minutes)
{
    if (!p) return false;
    uint8_t h=0,m=0;
    for (uint8_t i=0;i<5;++i) {
        char c=*p++; if (!c) return false;
        if (i==2) { if (c!=':') return false; continue; }
        if (c<'0' || c>'9') return false;
        if (i<2) h=(uint8_t)(h*10u+c-'0'); else m=(uint8_t)(m*10u+c-'0');
    }
    if (*p || h>23 || m>59) return false;
    *minutes=(uint16_t)h*60u+m; return true;
}
void clock_format_hhmm(uint16_t minutes, char text[6])
{
    two((uint8_t)(minutes/60u),text); text[2]=':'; two((uint8_t)(minutes%60u),text+3); text[5]=0;
}
ClockMode clock_mode(const ClockSettings *s, const ClockTime *t, bool valid)
{
    if (!s->automatic) return CLOCK_FIXED;
    if (!valid) return CLOCK_FALLBACK;
    uint16_t minute=(uint16_t)t->hour*60u+t->minute;
    bool day=s->day_start<s->night_start ? minute>=s->day_start && minute<s->night_start :
        minute>=s->day_start || minute<s->night_start;
    return day?CLOCK_DAY:CLOCK_NIGHT;
}

void clock_format(const ClockTime *t, char text[20])
{
    two((uint8_t)(t->year/100u),text);
    two((uint8_t)(t->year%100u),text+2);
    text[4]='-'; two(t->month,text+5);
    text[7]='-'; two(t->day,text+8);
    text[10]=' '; two(t->hour,text+11);
    text[13]=':'; two(t->minute,text+14);
    text[16]=':'; two(t->second,text+17);
    text[19]=0;
}

void clock_display_frame(const ClockTime *t, bool valid, bool test, bool twelve_hour,
                         uint8_t frame[JCLOCK_DISPLAY_BYTES])
{
    frame[0]=0x76; /* Legacy S7S clear and reset cursor. */
    frame[5]=0x77; frame[6]=0; /* punctuation */
    if (test) {
        frame[1]='1'; frame[2]='2'; frame[3]='3'; frame[4]='4';
        frame[6]=0x10;
    } else if (valid) {
        char digits[4];
        uint8_t hour=t->hour;
        if (twelve_hour) { hour=(uint8_t)(hour%12u); if (!hour) hour=12; }
        two(hour,digits); two(t->minute,digits+2);
        if (twelve_hour && hour<10) digits[0]='x';
        for (uint8_t i=0;i<4;++i) frame[1+i]=(uint8_t)digits[i];
        frame[6]=(uint8_t)(0x10u|((twelve_hour && t->hour>=12)?0x08u:0));
    } else {
        for (uint8_t i=1;i<5;++i) frame[i]='x'; /* Legacy blank character. */
    }
}

bool clock_timestamp(const ClockTime *t, uint32_t *stamp)
{
    if (t->year<2000 || t->year>2099 || t->month<1 || t->month>12 ||
        t->day<1 || t->day>month_days(t->year,t->month) ||
        t->hour>23 || t->minute>59 || t->second>59) return false;
    uint16_t y=t->year-2000u;
    uint16_t days=(uint16_t)(365u*y+(y+3u)/4u+t->day-1u);
    for (uint8_t m=1;m<t->month;++m) days+=month_days(t->year,m);
    *stamp=(uint32_t)days*86400UL+(uint32_t)t->hour*3600UL+
        (uint32_t)t->minute*60UL+t->second;
    return true;
}
static uint8_t log_tag(const uint8_t *r)
{
    uint8_t crc=0;
    for (uint8_t i=0;i<4;++i) {
        crc^=r[i];
        for (uint8_t b=0;b<8;++b) crc=(uint8_t)((crc<<1)^((crc&0x80u)?7u:0));
    }
    /* Zero is uncommitted; FF is erased. */
    return (uint8_t)(crc%254u+1u);
}
void clock_log_encode(uint32_t stamp, uint8_t r[JCLOCK_LOG_BYTES])
{
    for (uint8_t i=0;i<4;++i) { r[i]=(uint8_t)stamp; stamp>>=8; }
    r[4]=log_tag(r);
}
bool clock_log_decode(const uint8_t r[JCLOCK_LOG_BYTES], uint32_t *stamp)
{
    if (r[4]!=log_tag(r)) return false;
    uint32_t n=0;
    for (uint8_t i=4;i>0;--i) n=(n<<8)|r[i-1];
    if (n>3155759999UL) return false;
    *stamp=n; return true;
}
int32_t clock_log_day(uint32_t stamp)
{
    return (int32_t)(stamp/86400UL)-(stamp%86400UL<43200UL?1:0);
}
bool clock_from_timestamp(uint32_t stamp, ClockTime *t)
{
    if (stamp>3155759999UL) return false;
    uint16_t days=(uint16_t)(stamp/86400UL);
    t->weekday=(uint8_t)((days+5u)%7u+1u);
    uint32_t sec=stamp%86400UL;
    t->hour=(uint8_t)(sec/3600UL); t->minute=(uint8_t)(sec/60UL%60UL); t->second=(uint8_t)(sec%60UL);
    t->year=2000;
    while (days>=365u+(month_days(t->year,2)==29)) {
        days-=(uint16_t)(365u+(month_days(t->year,2)==29)); ++t->year;
    }
    t->month=1;
    while (days>=month_days(t->year,t->month)) { days-=month_days(t->year,t->month); ++t->month; }
    t->day=(uint8_t)(days+1u); return true;
}
