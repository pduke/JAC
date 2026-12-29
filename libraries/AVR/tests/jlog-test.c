/*
 * JAC - JSON Automation Console
 * File: jlog-test.c
 * Description: Host clock integration with real TWI and JAC state machines.
 * Author: Paul Duke
 * Created: 2026-12-20
 * SPDX-License-Identifier: MIT
 */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <util/twi.h>
#include "jac-client-keywords.h"
#define JLOG_EXTERNAL_EEPROM 0
#define main firmware_main
#include "../examples/jlog-avr/main.c"
#undef main
#define W(k) JAC_WIRE_WORD(k)

unsigned mock_eeprom_writes;
volatile uint8_t TCCR0A,TCCR0B,TCNT0,OCR0A,TIFR0,TIMSK0;
volatile uint8_t TWBR,TWSR,TWCR,TWDR;
volatile uint8_t DDRB,PORTB,SPCR,SPSR,SPDR;
volatile uint8_t DDRD,PORTD,PIND=0xFF,TCCR1A,TCCR1B;
volatile uint16_t OCR1A;
void TWI_vect(void);
static char tx[32768];
static size_t used;
static const char *rx="";
void jac_uart_init(void) {}
int jac_write(uint8_t ch) {
    assert(used+1<sizeof tx); tx[used++]=(char)ch; tx[used]=0; return 0;
}
int jac_read(void) { return *rx ? (unsigned char)*rx++ : -1; }
static void clear(void) { used=0; tx[0]=0; }
static void event(uint8_t status,uint8_t byte) { TWSR=status; TWDR=byte; TWI_vect(); }
static void advance(uint32_t n) { ticks+=n; }
static const char datetime[]=
    "{\"" W(REP) "\":\"" W(DATETIME) "\",\"" W(YEAR) "\":\"2026\","
    "\"" W(MONTH) "\":\"12\",\"" W(DAY) "\":\"20\",\"" W(HOUR) "\":\"11\","
    "\"" W(MINUTE) "\":\"22\",\"" W(SECOND) "\":\"33\",\"" W(WEEKDAY) "\":\"7\"}\n";

static void complete_rtc(const uint8_t raw[16]) {
    assert((phase==BUS_RTC || phase==BUS_SYNC_READ || phase==BUS_SYNC_FINAL) && (TWCR&_BV(TWSTA)));
    event(TW_START,0); assert(TWDR==0xD0);
    event(TW_MT_SLA_ACK,0); assert(TWDR==0);
    event(TW_MT_DATA_ACK,0); assert(TWCR&_BV(TWSTA));
    event(TW_REP_START,0); assert(TWDR==0xD1);
    event(TW_MR_SLA_ACK,0);
    for (unsigned i=0;i<15;++i) { assert(TWCR&_BV(TWEA)); event(TW_MR_DATA_ACK,raw[i]); }
    assert(!(TWCR&_BV(TWEA))); event(TW_MR_DATA_NACK,raw[15]);
    assert(TWCR&_BV(TWSTO)); TWCR&=(uint8_t)~_BV(TWSTO); loop();
}
static void complete_display(const uint8_t expected[JCLOCK_DISPLAY_BYTES]) {
    if (phase==BUS_DISPLAY_NEEDED) loop();
    if (phase==BUS_IDLE) {
        assert(frame_valid && !memcmp(last_frame,expected,JCLOCK_DISPLAY_BYTES));
        loop(); return;
    }
    assert(phase==BUS_DISPLAY && (PORTB&_BV(PB2)));
    for (unsigned i=0;i<JCLOCK_DISPLAY_BYTES;++i) {
        advance(1); loop();
        assert(!(PORTB&_BV(PB2)) && SPDR==expected[i]);
        SPSR|=_BV(SPIF); loop(); SPSR&=(uint8_t)~_BV(SPIF);
        assert(!!(PORTB&_BV(PB2))==(i==0 || i==4 || i==6));
    }
    assert(phase==BUS_IDLE && display_result==DISPLAY_SENT);
    loop();
}
static void complete_write(const uint8_t *expected, unsigned len) {
    assert((phase==BUS_SYNC_WRITE || phase==BUS_SYNC_CLEAR) && (TWCR&_BV(TWSTA)));
    event(TW_START,0); assert(TWDR==0xD0);
    event(TW_MT_SLA_ACK,0);
    for (unsigned i=0;i<len;++i) { assert(TWDR==expected[i]); event(TW_MT_DATA_ACK,0); }
    assert(TWCR&_BV(TWSTO)); TWCR&=(uint8_t)~_BV(TWSTO); loop();
}
static void navigate(const char *id) {
    char msg[64]; snprintf(msg,sizeof msg,"{\"%s\":\"%s\",\"ID\":\"%s\"}\n",W(REP),W(ACTION),id);
    clear(); rx=msg; loop(); assert(!*rx); rx="";
}
static void request_sync(void) {
    clear(); rx="{\"" W(REP) "\":\"" W(ACTION) "\",\"ID\":\"5\"}\n";
    loop(); assert(sync_state==SYNC_WAIT && strstr(tx,"\"" W(DATETIME) "\""));
}
static void sync_tests(void) {
    static const uint8_t calendar_write[]={0,0x33,0x22,0x11,7,0x20,0x12,0x26};
    static const uint8_t flag_write[]={0x0F,0x6B};
    static const uint8_t correct[]={0x76,'1','1','2','2',0x77,0x10};
    static const uint8_t old[]={0x76,'0','9','3','4',0x77,0x10};
    static const uint8_t blank[]={0x76,'x','x','x','x',0x77,0};
    uint8_t raw[16]={0x33,0x22,0x11,7,0x20,0x12,0x26}; raw[15]=0xE8;
    /* Unsolicited full DATETIME never starts a write. */
    clear(); rx=datetime; loop(); assert(sync_state==SYNC_IDLE && phase==BUS_IDLE);
    request_sync();
    rx="{\"" W(REP) "\":\"" W(DATETIME) "\",\"" W(YEAR) "\":\"2026\"}\n";
    loop(); assert(sync_state==SYNC_INVALID && phase==BUS_IDLE);
    request_sync(); char invalid[sizeof datetime]; strcpy(invalid,datetime);
    char *day=strstr(invalid,"\"" W(DAY) "\":\"20\""); assert(day); day[strlen(W(DAY))+4]='9';
    rx=invalid; loop(); assert(sync_state==SYNC_INVALID && phase==BUS_IDLE);
    request_sync(); advance(3000); loop(); assert(sync_state==SYNC_TIMEOUT && phase==BUS_RTC);
    complete_rtc(raw); complete_display(blank);
    rx=datetime; loop(); assert(sync_state==SYNC_TIMEOUT && phase==BUS_IDLE);
    request_sync(); rx="{\"" W(REP) "\":\"" W(DISCONNECT) "\"}\n";
    loop(); assert(sync_state==SYNC_CANCELLED && !ready && phase==BUS_IDLE);
    rx=datetime; loop(); assert(ready && sync_state==SYNC_CANCELLED);
    request_sync(); rx=datetime; loop(); assert(sync_state==SYNC_ACTIVE && phase==BUS_SYNC_WRITE);
    event(TW_START,0); event(TW_MT_SLA_NACK,0); TWCR&=(uint8_t)~_BV(TWSTO); loop();
    assert(sync_state==SYNC_IO && sync_result==TWI_ADDRESS_NACK && phase==BUS_RTC);
    complete_rtc(raw); complete_display(blank);
    request_sync(); rx=datetime; loop(); complete_write(calendar_write,sizeof calendar_write);
    raw[2]=0x09; raw[15]=0; complete_rtc(raw);
    assert(sync_state==SYNC_VERIFY && phase==BUS_RTC);
    raw[1]=0x34; complete_rtc(raw); complete_display(old);
    request_sync(); rx=datetime; loop(); complete_write(calendar_write,sizeof calendar_write);
    raw[1]=0x22; raw[2]=0x11; raw[15]=0xE8; complete_rtc(raw);
    assert(phase==BUS_SYNC_CLEAR); complete_write(flag_write,sizeof flag_write);
    complete_rtc(raw); assert(sync_state==SYNC_VERIFY && phase==BUS_RTC);
    complete_rtc(raw); complete_display(blank);
    request_sync(); rx=datetime; loop(); complete_write(calendar_write,sizeof calendar_write);
    complete_rtc(raw); complete_write(flag_write,sizeof flag_write);
    raw[15]=0x68; raw[0]=0x34; complete_rtc(raw);
    assert(sync_state==SYNC_OK && !oscillator_stop && phase==BUS_RTC);
    complete_rtc(raw); complete_display(correct); assert(strstr(tx,"Synchronized - verified"));
    clear(); rx="{\"" W(REP) "\":\"" W(DISCONNECT) "\"}\n"; loop();
    advance(1000); loop(); raw[0]=0x35; complete_rtc(raw); complete_display(correct);
    assert(!ready && clock_time.second==35);
    rx=datetime; loop(); assert(ready && sync_state==SYNC_OK && phase==BUS_IDLE);
}

static void complete_brightness(uint8_t expected);
static void brightness_tests(void) {
    static const uint8_t correct[]={0x76,'1','1','2','2',0x77,0x10};
    uint8_t raw[16]={0x36,0x22,0x11,7,0x20,0x12,0x26};
    assert(ready && !brightness_done && !settings_active);
    assert(!strstr(tx,"Apply Brightness") && !strstr(tx,"Display brightness (selected %)"));
    assert(!strstr(tx,"\"" W(ADDBUTTON) "\",\"ID\":\"52\""));
    assert(strstr(tx,"Automatic day/night"));
    /* Verify the two display widgets have the configured LIVE setting. */
    const char *field="\"" W(LIVE) "\":\""
#if JLOG_LIVE_DISPLAY
        W(ON)
#else
        W(OFF)
#endif
        "\"";
    const char *day=strstr(tx,"\"" W(REQ) "\":\"" W(ADDSEEK) "\",\"ID\":\"14\"");
    const char *night=strstr(tx,"\"" W(REQ) "\":\"" W(ADDSEEK) "\",\"ID\":\"15\"");
    assert(day && night);
    assert(strstr(day,field) && strstr(day,field)<strchr(day,'\n'));
    assert(strstr(night,field) && strstr(night,field)<strchr(night,'\n'));
    /* Repeated calendar reads in the same minute do not redraw. */
    advance(1000); loop(); complete_rtc(raw);
    assert(phase==BUS_IDLE && frame_valid && !memcmp(last_frame,correct,sizeof correct)); loop();
    rx="{\"" W(REP) "\":\"" W(ACTION) "\",\"ID\":\"14\",\"" W(LEVEL) "\":\"50\"}\n";
    loop(); assert(draft.day_level==50 && settings.day_level==80);
    jac_receive(JAC_ACTION,ID_DAY_LEVEL,JAC_LEVEL,"101");
    assert(draft.day_level==50);
#if JLOG_LIVE_DISPLAY
    assert(phase==BUS_BRIGHTNESS && display_preview==PREVIEW_DAY);
    /* While day is in flight, only the newest night value should be sent. */
    jac_receive(JAC_ACTION,ID_NIGHT_LEVEL,JAC_LEVEL,"40");
    jac_receive(JAC_ACTION,ID_NIGHT_LEVEL,JAC_LEVEL,"60");
    assert(brightness_pending && brightness_requested==60 && draft.night_level==60);
    complete_brightness(127); assert(brightness_sent==50 && phase==BUS_BRIGHTNESS);
    complete_brightness(102); assert(brightness_sent==60 && display_preview==PREVIEW_NIGHT);
    complete_rtc(raw); complete_display(correct);
    assert(!strcmp(mode_text(),"Preview: night brightness"));
    assert(settings.night_level==20 && mock_eeprom_writes==0);
    /* Leaving Settings restores the saved/default level, even if SPI fails. */
    navigate("40");
    assert(display_preview==PREVIEW_NONE && brightness_requested==80 && phase==BUS_BRIGHTNESS);
    advance(1); loop(); assert(SPDR==0x7A);
    SPSR|=_BV(SPIF); loop(); SPSR&=(uint8_t)~_BV(SPIF);
    advance(1); loop(); assert(SPDR==51);
    advance(20); loop(); assert(brightness_done && brightness_result==DISPLAY_FAULT);
    loop(); complete_rtc(raw); complete_display(correct);
    advance(1000); loop(); complete_rtc(raw); assert(phase==BUS_IDLE && !brightness_pending);
    navigate("41");
#else
    jac_receive(JAC_ACTION,ID_NIGHT_LEVEL,JAC_LEVEL,"60");
    assert(draft.night_level==60 && phase==BUS_IDLE && !brightness_pending);
    assert(display_preview==PREVIEW_NONE);
#endif
    assert(mock_eeprom_writes==0 && settings.day_level==80 && settings.night_level==20);
    draft=settings;
}

static void settings_core_tests(void) {
    ClockSettings cfg, restored;
    clock_settings_default(&cfg);
    uint8_t r[JCLOCK_SETTINGS_BYTES]; assert(clock_settings_encode(&cfg,r));
    assert(clock_settings_decode(r,&restored) && restored.day_start==420 && restored.night_start==1320 && restored.automatic && restored.led_level==20 && restored.led_night_level==2);
    /* Actual v1 layout and checksum, with default LED on migration. */
    uint8_t legacy[]={0xA5,1,1,0xA4,1,0x28,5,80,20,0};
    uint8_t crc=0;
    for (unsigned i=0;i<9;++i) {
        crc^=legacy[i];
        for (unsigned b=0;b<8;++b) crc=(uint8_t)((crc<<1)^((crc&0x80)?7:0));
    }
    legacy[9]=crc;
    assert(clock_settings_decode(legacy,&restored) && restored.led_level==20 && restored.day_start==420);
    legacy[1]=2; legacy[4]=1|(28<<3); legacy[6]=5|(1<<3);
    crc=0;
    for (unsigned i=0;i<9;++i) {
        crc^=legacy[i];
        for (unsigned b=0;b<8;++b) crc=(uint8_t)((crc<<1)^((crc&0x80)?7:0));
    }
    legacy[9]=crc;
    assert(clock_settings_decode(legacy,&restored) && restored.led_level==60 && restored.led_night_level==2);
    cfg.led_level=100; cfg.led_night_level=100; assert(clock_settings_encode(&cfg,r));
    assert(clock_settings_decode(r,&restored) && restored.led_level==100 && restored.led_night_level==100);
    cfg.led_night_level=0; assert(!clock_settings_encode(&cfg,r));
    cfg.led_night_level=2; cfg.led_level=0; assert(!clock_settings_encode(&cfg,r));
    clock_settings_default(&cfg); assert(clock_settings_encode(&cfg,r));
    for (unsigned i=0;i<sizeof r;++i) {
        r[i]^=1; assert(!clock_settings_decode(r,&restored)); r[i]^=1;
    }
    cfg.day_start=cfg.night_start; assert(!clock_settings_encode(&cfg,r));
    clock_settings_default(&cfg); uint16_t mins;
    assert(clock_parse_hhmm("00:00",&mins) && mins==0);
    assert(clock_parse_hhmm("23:59",&mins) && mins==1439);
    assert(!clock_parse_hhmm("24:00",&mins) && !clock_parse_hhmm("07:60",&mins));
    assert(!clock_parse_hhmm("7:00",&mins) && !clock_parse_hhmm("07:00x",&mins));
    char str[6]; clock_format_hhmm(420,str); assert(!strcmp(str,"07:00"));
    ClockTime t={2026,12,20,6,59,59,7};
    assert(clock_mode(&cfg,&t,true)==CLOCK_NIGHT); t.hour=7; t.minute=0;
    assert(clock_mode(&cfg,&t,true)==CLOCK_DAY); t.hour=22;
    assert(clock_mode(&cfg,&t,true)==CLOCK_NIGHT);
    cfg.day_start=1320; cfg.night_start=420;
    assert(clock_mode(&cfg,&t,true)==CLOCK_DAY); t.hour=0;
    assert(clock_mode(&cfg,&t,true)==CLOCK_DAY); t.hour=7;
    assert(clock_mode(&cfg,&t,true)==CLOCK_NIGHT);
    assert(clock_mode(&cfg,&t,false)==CLOCK_FALLBACK);
    cfg.automatic=false; assert(clock_mode(&cfg,&t,true)==CLOCK_FIXED);
    uint8_t frame[JCLOCK_DISPLAY_BYTES]; t.hour=0; t.minute=1;
    clock_display_frame(&t,true,false,true,frame); assert(!memcmp(frame+1,"1201",4) && frame[6]==0x10);
    t.hour=12; clock_display_frame(&t,true,false,true,frame); assert(!memcmp(frame+1,"1201",4) && frame[6]==0x18);
    t.hour=13; clock_display_frame(&t,true,false,true,frame); assert(!memcmp(frame+1,"x101",4) && frame[6]==0x18);
    clock_display_frame(&t,true,false,false,frame); assert(!memcmp(frame+1,"1301",4) && frame[6]==0x10);
}
static void complete_brightness(uint8_t expected) {
    if (phase==BUS_IDLE) loop();
    assert(phase==BUS_BRIGHTNESS);
    for (unsigned i=0;i<2;++i) {
        advance(1); loop(); assert(SPDR==(i?expected:0x7A) && !(PORTB&_BV(PB2)));
        SPSR|=_BV(SPIF); loop(); SPSR&=(uint8_t)~_BV(SPIF);
        assert(!!(PORTB&_BV(PB2))==(i==1));
    }
    assert(phase==BUS_IDLE && brightness_known);
    loop();
}
static void save_request(void) {
    clear(); rx="{\"" W(REP) "\":\"" W(ACTION) "\",\"ID\":\"16\"}\n"; loop();
    assert(save_state==SAVE_WAIT && strstr(tx,W(GETEDIT)));
}
static void settings_integration(void) {
    static const uint8_t daytime[]={0x76,'1','1','2','2',0x77,0x10};
    static const uint8_t nighttime[]={0x76,'1','0','0','0',0x77,0x18};
    static const uint8_t blank[]={0x76,'x','x','x','x',0x77,0};
    uint8_t raw[16]={0x36,0x22,0x11,7,0x20,0x12,0x26};
    assert(ready && !settings_active && mock_eeprom_writes==0);
    rx="{\"" W(REP) "\":\"" W(ACTION) "\",\"ID\":\"11\",\"" W(STATE) "\":\"" W(ON) "\"}\n";
    loop(); assert(draft.twelve_hour && !settings.twelve_hour && mock_eeprom_writes==0);
    save_request();
    rx="{\"" W(REP) "\":\"" W(ACTION) "\",\"ID\":\"12\",\"" W(TEXT) "\":\"24:00\"}\n"
       "{\"" W(REP) "\":\"" W(ACTION) "\",\"ID\":\"13\",\"" W(TEXT) "\":\"22:00\"}\n";
    loop(); assert(save_state==SAVE_INVALID && mock_eeprom_writes==0);
    rx="{\"" W(REP) "\":\"" W(ACTION) "\",\"ID\":\"22\",\"" W(LEVEL) "\":\"60\"}\n";
    loop(); assert(draft.led_level==60 && settings.led_level==20 && led_preview && OCR1A==153);
    rx="{\"" W(REP) "\":\"" W(ACTION) "\",\"ID\":\"51\",\"" W(LEVEL) "\":\"3\"}\n";
    loop(); assert(draft.led_night_level==3 && settings.led_night_level==2 && led_preview && OCR1A==7);
    button_service(preview_started+1000); assert(OCR1A==7);
    button_service(preview_started+1200); assert(OCR1A==3);
    button_service(preview_started+1400); assert(!led_preview && OCR1A==0);
    save_request();
    static const char times[]="{\"" W(REP) "\":\"" W(ACTION) "\",\"ID\":\"12\",\"" W(TEXT) "\":\"07:00\"}\n"
       "{\"" W(REP) "\":\"" W(ACTION) "\",\"ID\":\"13\",\"" W(TEXT) "\":\"22:00\"}\n";
    rx=times; loop(); assert(save_state==SAVE_WRITING && ee_settings[0]==0);
    for (unsigned i=0;i<JCLOCK_SETTINGS_BYTES+1;++i) loop();
    assert(save_state==SAVE_OK && settings_active && settings.twelve_hour && mode==CLOCK_DAY);
    ClockSettings saved; assert(clock_settings_decode(ee_settings,&saved) && saved.twelve_hour && saved.led_level==60 && saved.led_night_level==3);
    complete_brightness(51); complete_rtc(raw); complete_display(daytime);
    unsigned writes=mock_eeprom_writes; assert(writes>0);
    save_request(); rx=times; loop(); assert(save_state==SAVE_OK && mock_eeprom_writes==writes);
    /* Save of unchanged settings may request a fresh display read, not a brightness write. */
    if (phase==BUS_RTC) { complete_rtc(raw); complete_display(daytime); }
    clear(); rx="{\"" W(REP) "\":\"" W(DISCONNECT) "\"}\n"; loop();
    advance(1000); loop(); raw[1]=0; raw[2]=0x22; complete_rtc(raw); complete_display(nighttime);
    assert(mode==CLOCK_NIGHT && phase==BUS_BRIGHTNESS && !ready);
    complete_brightness(203); complete_rtc(raw); complete_display(nighttime);
    assert(brightness_sent==20 && mock_eeprom_writes==writes);
    advance(1000); loop(); complete_rtc(raw); assert(phase==BUS_IDLE && !brightness_pending);
    advance(1000); loop(); raw[15]=0x80; complete_rtc(raw); complete_display(blank);
    assert(mode==CLOCK_FALLBACK && phase==BUS_BRIGHTNESS);
    complete_brightness(51); complete_rtc(raw); complete_display(blank);
    assert(brightness_sent==80 && mock_eeprom_writes==writes);
    /* Load the saved record again as on reset. */
    memset(&settings,0,sizeof settings); memset(&draft,0,sizeof draft); setup();
    assert(settings_active && settings.twelve_hour && draft.day_level==80 && settings.night_level==20);
}

static void core_test(void) {
    ClockTime t;
    uint8_t raw[16]={0x59,0x58,0x23,7,0x29,0x02,0x24};
    assert(clock_decode(raw,&t) && t.year==2024 && t.day==29 && t.hour==23);
    raw[6]=0x23; assert(!clock_decode(raw,&t));
    raw[6]=0; raw[5]=0x82; assert(!clock_decode(raw,&t)); /* 2100 not leap */
    raw[5]=2; assert(clock_decode(raw,&t)); /* 2000 leap */
    raw[2]=0x52; assert(clock_decode(raw,&t)&&t.hour==0);
    raw[2]=0x72; assert(clock_decode(raw,&t)&&t.hour==12);
    raw[2]=0x61; assert(clock_decode(raw,&t)&&t.hour==13);
    raw[2]=0x41; assert(clock_decode(raw,&t)&&t.hour==1);
    raw[2]=0x40; assert(!clock_decode(raw,&t));
    raw[2]=0x24; assert(!clock_decode(raw,&t));
    raw[2]=0x23; raw[0]=0x6A; assert(!clock_decode(raw,&t));
    raw[0]=0; raw[3]=0; assert(!clock_decode(raw,&t));
    raw[3]=1; raw[4]=0x31; raw[5]=4; assert(!clock_decode(raw,&t));
    raw[4]=0x30; assert(clock_decode(raw,&t));
    ClockTime request={2024,2,29,23,59,59,4}, actual={2024,3,1,0,0,1,5};
    uint8_t frame[8]; assert(clock_encode(&request,frame));
    assert(frame[0]==0 && frame[1]==0x59 && frame[3]==0x23 && frame[4]==4 && frame[5]==0x29 && frame[6]==2 && frame[7]==0x24);
    assert(clock_matches(&request,&actual)); actual.second=2; assert(!clock_matches(&request,&actual));
    request.weekday=5; assert(!clock_encode(&request,frame));
    request.weekday=4; request.year=2023; assert(!clock_encode(&request,frame));
    request.year=2100; assert(!clock_encode(&request,frame));
    char text[20]; clock_format(&t,text); assert(!strcmp(text,"2000-04-30 23:58:00"));
}


static void log_tests(void)
{
    uint32_t stamp, decoded;
    ClockTime t={2000,1,1,0,0,0,6};
    assert(clock_timestamp(&t,&stamp) && stamp==0);
    t=(ClockTime){2000,3,1,0,0,0,3};
    assert(clock_timestamp(&t,&stamp) && stamp==60UL*86400UL);
    t=(ClockTime){2099,12,31,23,59,59,4};
    assert(clock_timestamp(&t,&stamp) && stamp==3155759999UL);
    t.year=2100; assert(!clock_timestamp(&t,&stamp));
    uint8_t r[JCLOCK_LOG_BYTES];
    clock_log_encode(stamp,r);
    assert(clock_log_decode(r,&decoded) && decoded==stamp);
    for (unsigned i=0;i<sizeof r;++i) {
        r[i]^=1; assert(!clock_log_decode(r,&decoded)); r[i]^=1;
    }
    assert(clock_log_day(43199)==-1 && clock_log_day(43200)==0);
    assert(clock_log_day(86400)==0 && clock_log_day(129600)==1);
    assert(clock_from_timestamp(stamp,&t) && t.year==2099 && t.day==31 && t.second==59);

    /* The release timer itself must survive 32-bit millisecond rollover. */
    uint32_t now=UINT32_MAX-50u;
    button_armed=false; button_raw=button_stable=true; PIND=0xFF;
    log_state=LOG_IDLE; led_pattern=LOG_IDLE;
    button_service(now); button_service(now+99);
    assert(!button_armed);
    button_service(now+100); assert(button_armed && !button_stable);
    /* A held button at boot cannot log until a stable release and fresh press.
       Put the ten-ms press boundary across timer rollover as well. */
    now=UINT32_MAX-235u;
    button_armed=false; button_raw=button_stable=true; PIND=0;
    button_changed=now; log_state=LOG_IDLE; led_pattern=LOG_IDLE;
    button_service(now+100); assert(log_state==LOG_IDLE && !button_armed);
    PIND=0xFF; button_service(now+110); button_service(now+209);
    assert(!button_armed);
    button_service(now+210); assert(button_armed && !button_stable);
    /* A nine-ms glitch is ignored; press bounce restarts the ten-ms timer. */
    PIND=0; button_service(now+220); button_service(now+229);
    assert(log_state==LOG_IDLE);
    PIND=0xFF; button_service(now+229);
    PIND=0; button_service(now+230); button_service(now+239);
    assert(log_state==LOG_IDLE);
    button_service(now+240); assert(log_state==LOG_REQUEST && !button_armed);
    /* Model completion; a held switch and an incomplete release must not repeat. */
    log_state=LOG_IDLE;
    button_service(now+400); assert(log_state==LOG_IDLE && !button_armed);
    PIND=0xFF; button_service(now+410); button_service(now+509);
    assert(!button_armed && button_stable);
    PIND=0; button_service(now+509); button_service(now+620);
    assert(log_state==LOG_IDLE && !button_armed);
    PIND=0xFF; button_service(now+630); button_service(now+729);
    assert(!button_armed);
    button_service(now+730); assert(button_armed && !button_stable);
    PIND=0; button_service(now+731); button_service(now+740);
    assert(log_state==LOG_IDLE);
    button_service(now+741); assert(log_state==LOG_REQUEST && !button_armed);
    /* Fresh RTC read is requested instead of taking the cached calendar. */
    ready=false; phase=BUS_IDLE; sync_state=SYNC_IDLE; last_cycle=millis();
    last_probe=millis(); test_active=false; brightness_pending=false;
    loop(); assert(phase==BUS_RTC && log_state==LOG_READING);
    uint8_t raw[16]={0x01,0x02,0x03,7,0x20,0x12,0x26};
    complete_rtc(raw);
    assert(log_state==LOG_SELECT || log_state==LOG_WRITING);
    for (unsigned i=0;i<7;++i) log_service(millis());
    assert(log_state==LOG_OK && log_count==1 && clock_log_decode(ee_log[0],&decoded));
    assert(clock_timestamp(&clock_time,&stamp) && decoded==stamp);
    uint32_t saved_stamp=stamp;
    unsigned writes=mock_eeprom_writes;
    button_service(led_started+100); assert(OCR1A==3 && (TCCR1A&_BV(COM1A1)));
    button_service(led_started+200); assert(OCR1A==7);
    button_service(led_started+400); assert(OCR1A==0);
    button_service(led_started+600); assert(OCR1A==0);
    button_service(led_started+1000); assert(OCR1A==0 && !(TCCR1A&_BV(COM1A1)));
    assert(log_state==LOG_OK && mock_eeprom_writes==writes);
    /* Invalid RTC must not create a record. */
    log_state=LOG_READING; oscillator_stop=true;
    log_capture(now); assert(log_state==LOG_BAD_TIME && log_count==1);
    assert(mock_eeprom_writes==writes);
    oscillator_stop=false;

    /* Power cut after any pre-commit step leaves the new slot invalid. */
    for (unsigned cut=1;cut<=5;++cut) {
        memset(ee_log[1],0xFF,JCLOCK_LOG_BYTES);
        log_stamp=saved_stamp+1; clock_log_encode(log_stamp,log_record);
        log_state=LOG_SELECT;
        for (unsigned i=0;i<cut;++i) log_service(now);
        assert(!clock_log_decode(ee_log[1],&decoded));
        assert(clock_log_decode(ee_log[0],&decoded) && decoded==saved_stamp);
    }
    log_service(now); log_service(now);
    assert(log_state==LOG_OK && log_count==2);
    /* Restore count from EEPROM after reset; nothing is re-written. */
    writes=mock_eeprom_writes; log_count=0; log_count_records();
    assert(log_count==2 && mock_eeprom_writes==writes);

    /* Full storage evicts the whole oldest night, even after restart.
     * Two records on the old night; the rest are newer. */
    uint32_t base=86400UL*100+43200UL;
    for (unsigned i=0;i<JCLOCK_LOG_CAPACITY;++i)
        clock_log_encode(base+(i<2?i:86400UL+i),ee_log[i]);
    log_stamp=base+172800UL; clock_log_encode(log_stamp,log_record);
    log_state=LOG_SELECT;
    for (unsigned i=0;i<40 && log_state<LOG_OK;++i) log_service(now);
    assert(log_state==LOG_OK && log_count==JCLOCK_LOG_CAPACITY-1);
    assert(clock_log_decode(ee_log[0],&decoded) && decoded==log_stamp);
    assert(!clock_log_decode(ee_log[1],&decoded));
    assert(clock_log_decode(ee_log[2],&decoded) && decoded==base+86402UL);
    /* Available space means no expiration, even for a very old entry. */
    clock_log_encode(1,ee_log[5]);
    log_stamp+=86400UL*100; clock_log_encode(log_stamp,log_record);
    log_state=LOG_SELECT; for (unsigned i=0;i<7;++i) log_service(now);
    assert(log_state==LOG_OK && log_count==JCLOCK_LOG_CAPACITY);
    assert(clock_log_decode(ee_log[5],&decoded) && decoded==1);
    /* Confirmed clear resumes after interrupted purge; only valid tags cleared. */
    purge_begin(PURGE_ALL,0,false);
    for (unsigned i=0;i<10;++i) log_service(now);
    assert(purge_valid(ee_storage.journal));
    setup(); assert(log_state==LOG_PURGE);
    for (unsigned i=0;i<JCLOCK_LOG_CAPACITY*JCLOCK_LOG_BYTES+10 && log_state<LOG_OK;++i) log_service(now);
    assert(log_state==LOG_CLEARED && log_count==0 && !purge_valid(ee_storage.journal));
    /* Eviction journal recovery: simulate power loss after one old record erased. */
    clock_log_encode(base,ee_log[0]); clock_log_encode(base+1,ee_log[1]);
    clock_log_encode(base+86400UL,ee_log[2]);
    purge_begin(PURGE_DAY,clock_log_day(base),true);
    for (unsigned i=0;i<7;++i) log_service(now);
    assert(purge_valid(ee_storage.journal) && !clock_log_decode(ee_log[0],&decoded));
    setup(); assert(log_state==LOG_PURGE);
    for (unsigned i=0;i<10 && log_state!=LOG_IDLE;++i) log_service(now);
    assert(log_state==LOG_IDLE && !clock_log_decode(ee_log[1],&decoded));
    assert(clock_log_decode(ee_log[2],&decoded) && log_count==1);
    /* The adjacent settings are untouched by all log writes. */
    ClockSettings cfg;
    assert(clock_settings_decode(ee_settings,&cfg) && cfg.twelve_hour);
}

static void override_tests(void)
{
    /* Override actual day/night levels without changing saved settings. */
    ready=true; page=PAGE_SETTINGS; phase=BUS_IDLE; log_state=LOG_IDLE;
    calendar_ok=true; oscillator_stop=false; clock_time=(ClockTime){2026,12,20,13,0,0,7};
    forced_mode=FORCE_AUTO; mode=255; brightness_pending=false;
    unsigned writes=mock_eeprom_writes;
    jac_receive(JAC_ACTION,ID_FORCE_NIGHT,JAC_END,NULL);
    assert(forced_mode==FORCE_NIGHT && mode==CLOCK_NIGHT && brightness_requested==settings.night_level);
    assert(led_preview && preview_level==settings.led_night_level && effective_led_level()==3);
    led_pattern=LOG_OK; led_started=millis();
    led_preview=false; button_service(led_started+200); assert(OCR1A==7);
    clock_time.hour=8; schedule_check(); assert(mode==CLOCK_NIGHT);
    /* An override arriving during an in-flight SPI transfer must remain pending. */
    bus_step(millis()); assert(phase==BUS_BRIGHTNESS && brightness_inflight==settings.night_level);
    jac_receive(JAC_ACTION,ID_FORCE_DAY,JAC_END,NULL);
    assert(mode==CLOCK_DAY && brightness_pending && brightness_requested==settings.day_level);
    assert(preview_level==settings.led_level && effective_led_level()==60);
    complete_brightness(203);
    assert(brightness_sent==20 && phase==BUS_BRIGHTNESS);
    /* Hardware service will send the queued day value (not misreport night). */
    assert(phase==BUS_BRIGHTNESS && brightness_inflight==80);
    complete_brightness(51); assert(brightness_sent==80);
    static const uint8_t raw[16]={0,0,0x13,7,0x20,0x12,0x26};
    static const uint8_t frame[]={0x76,'x','1','0','0',0x77,0x18};
    test_active=false; complete_rtc(raw); complete_display(frame);
    clock_time.hour=23;
    mode_preview_service(forced_started+1999); assert(forced_mode==FORCE_DAY);
    mode_preview_service(forced_started+2000);
    assert(forced_mode==FORCE_AUTO && mode==CLOCK_NIGHT && effective_led_level()==3);
    /* The switch is live, and turning it off holds the current mode. */
    jac_receive(JAC_ACTION,ID_AUTO,JAC_STATE,"" W(OFF));
    assert(!draft.automatic && settings.automatic && forced_mode==FORCE_NIGHT);
    jac_receive(JAC_ACTION,ID_FORCE_DAY,JAC_END,NULL);
    mode_preview_service(forced_started+10000);
    schedule_check(); assert(forced_mode==FORCE_DAY && mode==CLOCK_DAY);
    jac_receive(JAC_ACTION,ID_AUTO,JAC_STATE,"" W(ON));
    assert(draft.automatic && forced_mode==FORCE_AUTO && mode==CLOCK_NIGHT);
    /* Wrap-safe two-second preview; RTC schedule changes are respected. */
    select_mode(FORCE_DAY); forced_started=UINT32_MAX-1000u;
    mode_preview_service(998u); assert(forced_mode==FORCE_DAY);
    mode_preview_service(999u); assert(forced_mode==FORCE_AUTO && mode==CLOCK_NIGHT);
    assert(mock_eeprom_writes==writes);
    /* Auto OFF persists only on a verified Save. Manual mode itself stays volatile. */
    jac_receive(JAC_ACTION,ID_AUTO,JAC_STATE,"" W(OFF));
    candidate=draft; save_seen=3; save_bad=0; save_started=millis();
    save_state=SAVE_WAIT; draft_changed_during_save=false;
    for (unsigned i=0;i<JCLOCK_SETTINGS_BYTES+3;++i) save_service(millis());
    ClockSettings restored; assert(save_state==SAVE_OK && clock_settings_decode(ee_settings,&restored) && !restored.automatic);
    setup(); assert(!draft.automatic && forced_mode==FORCE_AUTO && effective_mode()==CLOCK_FIXED);
    ready=true; page=PAGE_SETTINGS;
    jac_receive(JAC_ACTION,ID_AUTO,JAC_STATE,"" W(ON));
    assert(draft.automatic && !settings.automatic);
    candidate=draft; save_seen=3; save_bad=0; save_started=millis(); save_state=SAVE_WAIT;
    draft_changed_during_save=false;
    for (unsigned i=0;i<JCLOCK_SETTINGS_BYTES+3;++i) save_service(millis());
    assert(save_state==SAVE_OK && clock_settings_decode(ee_settings,&restored) && restored.automatic);
    setup(); assert(draft.automatic && forced_mode==FORCE_AUTO);
}
static unsigned occurrences(const char *s,const char *needle)
{
    unsigned n=0; size_t len=strlen(needle);
    while ((s=strstr(s,needle))) { ++n; s+=len; }
    return n;
}
static void feedback_and_elapsed_tests(void)
{
    char text[14];
    elapsed_text(0,text); assert(!strcmp(text,"00:00:00"));
    elapsed_text(65,text); assert(!strcmp(text,"00:01:05"));
    elapsed_text(90061,text); assert(!strcmp(text,"25:01:01"));
    elapsed_text(UINT32_MAX,text); assert(!strcmp(text,"1193046:28:15"));
    /* Wrap-safe expiry, including while disconnected or on another page. */
    upload_state=UPLOAD_IDLE;
    log_finished(LOG_OK,UINT32_MAX-1000u);
    dirty=false;
    log_feedback_service(3998u); assert(log_state==LOG_OK && !dirty);
    log_feedback_service(3999u); assert(log_state==LOG_IDLE && dirty);
    assert(!strcmp(log_status(),""));
    log_finished(LOG_CLEARED,UINT32_MAX-1000u);
    dirty=false;
    log_feedback_service(3998u); assert(log_state==LOG_CLEARED && !dirty);
    log_feedback_service(3999u); assert(log_state==LOG_IDLE && dirty);
    assert(!strcmp(log_status(),""));
    log_finished(LOG_BAD_TIME,0);
    log_feedback_service(5000u); assert(log_state==LOG_BAD_TIME);
    log_state=LOG_IDLE;
    /* Timeouts apply to every terminal upload state, not an active upload. */
    for (uint8_t state=UPLOAD_SENT;state<=UPLOAD_EMPTY;++state) {
        upload_state=state; upload_finished_at=UINT32_MAX-1000u; dirty=false;
        log_feedback_service(3998u); assert(upload_state==state && !dirty);
        log_feedback_service(3999u); assert(upload_state==UPLOAD_IDLE && dirty);
        assert(!strcmp(upload_status(),""));
    }
    upload_state=UPLOAD_ACTIVE; log_feedback_service(500000u);
    assert(upload_state==UPLOAD_ACTIVE);
    upload_state=UPLOAD_IDLE;
}
static void screen_delta_tests(void)
{
    ready=true; paint_pending=false; page=PAGE_DIAG;
    rtc_done=display_done=true; rtc_result=init_result=TWI_SUCCESS;
    calendar_ok=true; oscillator_stop=false; display_result=DISPLAY_SENT;
    clear(); paint(); assert(occurrences(tx,"\"" W(SETTEXT) "\"")==2);
    clear(); update(); assert(!used);
    rtc_result=TWI_ADDRESS_NACK;
    update(); assert(strstr(tx,"Address NACK") && occurrences(tx,"\"" W(SETTEXT) "\"")==1);
    clear(); update(); assert(!used);
    rtc_result=TWI_SUCCESS; update(); assert(occurrences(tx,"\"" W(SETTEXT) "\"")==1);
    /* Fresh paint must send everything, even identical values. */
    clear(); paint(); assert(occurrences(tx,"\"" W(SETTEXT) "\"")==2);
    page=PAGE_CLOCK; brightness_known=true; brightness_sent=20;
    clock_time=(ClockTime){2026,12,24,10,0,0,4};
    clear(); paint(); assert(occurrences(tx,"\"" W(SETTEXT) "\"")==7);
    clear(); update(); assert(!used);
    clock_time.second=1; update(); assert(occurrences(tx,"\"" W(SETTEXT) "\"")==1);
    clear(); calendar_ok=false; update(); assert(occurrences(tx,"\"" W(SETTEXT) "\"")==2);
    clear(); calendar_ok=true; update(); assert(occurrences(tx,"\"" W(SETTEXT) "\"")==2);
    page=PAGE_SETTINGS; clear(); paint(); assert(occurrences(tx,"\"" W(SETTEXT) "\"")==4);
    clear(); update(); assert(!used);
    page=PAGE_LOG; clear(); paint(); assert(occurrences(tx,"\"" W(SETTEXT) "\"")==3);
    clear(); update(); assert(!used);
    upload_finished(UPLOAD_SENT); update(); assert(strstr(tx,"Data sent"));
    clear(); update(); assert(!used);
    log_feedback_service(upload_finished_at+4999u); update(); assert(!used);
    log_feedback_service(upload_finished_at+5000u); update();
    assert(strstr(tx,"\"ID\":\"23\",\"" W(TEXT) "\":\"\"") && occurrences(tx,"\"" W(SETTEXT) "\"")==1);
    clear(); update(); assert(!used);
    log_finished(LOG_CLEARED,millis()); update(); assert(strstr(tx,"Log cleared"));
    clear(); log_feedback_service(led_started+4999u); update(); assert(!used);
    log_feedback_service(led_started+5000u); update();
    assert(strstr(tx,"\"ID\":\"25\",\"" W(TEXT) "\":\"\"") && occurrences(tx,"\"" W(SETTEXT) "\"")==1);
}
static void remote_event_tests(void)
{
    /* Exercise the real Compact/Verbose wire parser on both screens. */
    static const char press[]="{\"" W(REP) "\":\"" W(ACTION) "\",\"ID\":\"55\"}\n";
    uint8_t raw[16]={0x01,0x02,0x03,7,0x20,0x12,0x26};
    uint32_t stamp;
    memset(ee_log,0xFF,sizeof ee_log);
    log_count_records();
    PIND=0xFF; ready=true; paint_pending=false;
    phase=BUS_IDLE; sync_state=SYNC_IDLE; save_state=SAVE_OK;
    brightness_pending=false; test_active=false; log_state=LOG_IDLE;
    last_cycle=millis();
    for (unsigned i=0;i<2;++i) {
        page=i?PAGE_LOG:PAGE_CLOCK;
        clear(); paint(); assert(strstr(tx,"Record Event") && strstr(tx,"Stored records (maximum 202)"));
        if (i) upload_state=UPLOAD_ACTIVE;
        rx=press; jac_poll(); rx="";
        assert(log_state==LOG_REQUEST && log_count==i);
        if (i) assert(upload_state==UPLOAD_INTERRUPTED);
        /* A second press during the outstanding request creates no extra entry. */
        rx=press; jac_poll(); rx=""; assert(log_state==LOG_REQUEST);
        loop(); assert(phase==BUS_RTC && log_state==LOG_READING);
        complete_rtc(raw);
        for (unsigned j=0;j<7;++j) log_service(millis());
        assert(log_state==LOG_OK && log_count==i+1 && led_pattern==LOG_OK);
        assert(clock_log_decode(ee_log[i],&stamp));
        assert(stamp==log_stamp);
        /* Both pages get the actual count and verified confirmation. */
        clear(); update();
        assert(strstr(tx,"Entry saved"));
        char count_cmd[64];
        snprintf(count_cmd,sizeof count_cmd,"\"ID\":\"21\",\"%s\":\"%u\"",W(TEXT),i+1);
        assert(strstr(tx,count_cmd));
        /* Drain any display work before the next simulated request. */
        phase=BUS_IDLE; brightness_pending=false; last_cycle=millis();
    }
    page=PAGE_SETTINGS; rx=press; jac_poll(); rx=""; assert(log_state==LOG_OK);
    page=PAGE_CONFIRM; rx=press; jac_poll(); rx=""; assert(log_state==LOG_OK);
    page=PAGE_CLOCK; ready=false; rx=press; jac_poll(); rx=""; assert(log_state==LOG_OK);
    ready=true; rx=press; jac_poll(); rx="";
    assert(log_state==LOG_REQUEST);
    /* RTC validation and failure handling are shared with the physical button. */
    log_state=LOG_READING; oscillator_stop=true; log_capture(millis());
    assert(log_state==LOG_BAD_TIME && log_count==2);
    oscillator_stop=false;
}
static void upload_tests(void)
{
    /* Out-of-order records, equal timestamps, invalid slots and epoch zero. */
    memset(ee_log,0xFF,sizeof ee_log);
    ClockTime t={2026,12,19,23,0,0,6}; uint32_t base;
    assert(clock_timestamp(&t,&base));
    clock_log_encode(base+3600UL,ee_log[0]);
    clock_log_encode(base,ee_log[2]);
    clock_log_encode(base+3600UL,ee_log[3]);
    clock_log_encode(0,ee_log[8]);
    log_count_records(); log_state=LOG_IDLE;
    ready=true; phase=BUS_IDLE; test_active=false; brightness_pending=false;
    last_cycle=millis(); save_state=SAVE_OK; sync_state=SYNC_IDLE;
    navigate("42");
    assert(page==PAGE_LOG && strstr(tx,"Stored records (maximum 202)") &&
           strstr(tx,"Upload Data") && strstr(tx,"Clear Stored Data"));
    unsigned writes=mock_eeprom_writes;
    navigate("44");
    for (unsigned i=0;i<6;++i) upload_service();
    assert(upload_state==UPLOAD_SENT && upload_count==4 && log_count==4 && mock_eeprom_writes==writes);
    const char *zero=strstr(tx,"2000-01-01 00:00:00");
    const char *first=strstr(tx,"2026-12-19 23:00:00");
    const char *next=strstr(tx,"2026-12-20 00:00:00");
    assert(zero && first && next && zero<first && first<next);
    assert(occurrences(tx,"\"" W(LOGWRITE) "\"")==4);
    assert(occurrences(tx,"2026-12-20 00:00:00")==2);
    assert(strstr(tx,"2000-01-01 00:00:00, 00:00:00\\u000A"));
    assert(strstr(tx,"2026-12-20 00:00:00, 01:00:00\\u000A"));
    assert(strstr(tx,"2026-12-20 00:00:00, 00:00:00\\u000A"));
    char gap[40]; snprintf(gap,sizeof gap,"2026-12-19 23:00:00, %lu:00:00",(unsigned long)(base/3600UL));
    assert(strstr(tx,gap));
    /* No automatic erase or replay. A repeat sends every record again. */
    navigate("44"); for (unsigned i=0;i<6;++i) upload_service();
    assert(upload_state==UPLOAD_SENT && upload_count==4 && mock_eeprom_writes==writes);
    navigate("44");
    jac_receive(JAC_DISCONNECT,0,JAC_END,NULL);
    assert(upload_state==UPLOAD_INTERRUPTED && !ready && log_count==4);
    clear(); upload_service(); assert(!used);
    ready=true; paint_pending=false;
    jac_receive(JAC_ACTION,ID_UPLOAD,JAC_END,NULL);
    upload_service(); log_state=LOG_REQUEST;
    upload_service(); assert(upload_state==UPLOAD_INTERRUPTED && log_count==4);
    log_state=LOG_IDLE;
    navigate("48"); assert(page==PAGE_CONFIRM && log_count==4);
    navigate("50"); assert(page==PAGE_LOG && log_count==4);
    navigate("49"); assert(log_count==4 && log_state==LOG_IDLE);
    navigate("48"); navigate("49"); assert(page==PAGE_LOG && log_busy());
    for (unsigned i=0;i<JCLOCK_LOG_CAPACITY*JCLOCK_LOG_BYTES+10;++i) log_service(millis());
    assert(log_count==0 && log_state==LOG_CLEARED);
    for (unsigned i=0;i<sizeof ee_log;++i) assert(((uint8_t *)ee_log)[i]==0xFF);
    ClockSettings restored; assert(clock_settings_decode(ee_settings,&restored) && restored.led_level==60 && restored.led_night_level==3);
    jac_receive(JAC_ACTION,ID_UPLOAD,JAC_END,NULL); upload_service(); assert(upload_state==UPLOAD_EMPTY);
    /* Maximum capacity is streamed without losing duplicates or wrapping count. */
    for (uint8_t i=0;i<JCLOCK_LOG_CAPACITY;++i) clock_log_encode(base,ee_log[i]);
    log_count_records(); clear(); jac_receive(JAC_ACTION,ID_UPLOAD,JAC_END,NULL);
    for (unsigned i=0;i<=JCLOCK_LOG_CAPACITY;++i) upload_service();
    assert(upload_state==UPLOAD_SENT && upload_count==202 && occurrences(tx,"\"" W(LOGWRITE) "\"")==202);
}
static void startup_brightness_tests(void)
{
    /* Night already reported as sent, but the display missed initial SPI. */
    ready=false; phase=BUS_IDLE; test_active=true;
    settings_active=true; draft.automatic=true; forced_mode=FORCE_AUTO;
    calendar_ok=true; oscillator_stop=false; clock_time.hour=23;
    mode=CLOCK_NIGHT; brightness_requested=brightness_sent=settings.night_level;
    brightness_known=true; brightness_pending=false;
    startup_started=millis(); startup_brightness_pending=true;
    startup_brightness_service(startup_started+2999u);
    assert(!brightness_pending && startup_brightness_pending);
    startup_brightness_service(startup_started+3000u);
    assert(!brightness_pending && startup_brightness_pending); /* test still active */
    test_active=false; startup_brightness_service(startup_started+3000u);
    assert(brightness_pending && !brightness_known && !startup_brightness_pending);
    assert(brightness_requested==settings.night_level);
    bus_step(millis()); assert(phase==BUS_BRIGHTNESS);
    complete_brightness((uint8_t)(254u-((uint16_t)settings.night_level*254u+50u)/100u));
    assert(brightness_known && brightness_sent==settings.night_level);
    startup_brightness_service(startup_started+4000u);
    assert(!brightness_pending && !startup_brightness_pending);
    /* No resend for unconfigured, never-selected defaults. */
    settings_active=false; mode=255; display_preview=PREVIEW_NONE;
    startup_brightness_pending=true; startup_brightness_service(startup_started+3000u);
    assert(!brightness_pending && !startup_brightness_pending);
}
int main(void) {
    static const uint8_t pattern[]={0x76,'1','2','3','4',0x77,0x10};
    static const uint8_t timeframe[]={0x76,'0','9','3','4',0x77,0x10};
    static const uint8_t blank[]={0x76,'x','x','x','x',0x77,0};
    uint8_t raw[16]={0x56,0x34,0x09,7,0x20,0x12,0x26};
    memset(&ee_storage,0xFF,sizeof ee_storage);
    core_test(); settings_core_tests();
    setup(); assert(TWBR==72 && OCR0A==249);
    assert(SPCR==(_BV(SPE)|_BV(MSTR)|_BV(SPR1)|_BV(SPR0)) && SPSR==0);
    assert((DDRB&0x3C)==0x2C && (PORTB&_BV(PB2)));
    loop(); assert(strstr(tx,"\"" W(DATETIME) "\"") && !ready);
    complete_rtc(raw); complete_display(pattern);
    assert(calendar_ok && !oscillator_stop && !ready && rtc_result==TWI_SUCCESS && display_result==DISPLAY_SENT);
    advance(3000); loop(); complete_rtc(raw); complete_display(timeframe);
    clear(); rx=datetime; loop(); assert(ready && strstr(tx,"2026-12-20 09:34:56") && strstr(tx,"calendar valid"));
    assert(!strstr(tx,"11:22:33")); /* Console time never overrides RTC. */
    navigate("43");
    clear(); rx="{\"" W(REP) "\":\"" W(ACTION) "\",\"ID\":\"4\"}\n";
    loop(); complete_rtc(raw); complete_display(pattern);
    assert(ready && test_active);
    advance(3000); loop(); raw[15]=0x80; complete_rtc(raw); complete_display(blank);
    assert(oscillator_stop && strstr(tx,"oscillator stop flag set"));
    clear(); rx="{\"" W(REP) "\":\"" W(DISCONNECT) "\"}\n";
    loop(); assert(!ready);
    advance(1000); loop();
    event(TW_START,0); event(TW_MT_SLA_NACK,0); TWCR&=(uint8_t)~_BV(TWSTO); loop();
    complete_display(blank); assert(rtc_result==TWI_ADDRESS_NACK && !calendar_ok);
    clear(); rx="{\"" W(REP) "\":\"" W(CONNECT) "\"}\n"; loop();
    assert(strstr(tx,"\"" W(DATETIME) "\"") && !ready);
    rx=datetime; loop(); assert(ready && strstr(tx,"Address NACK"));
    advance(1000); loop(); raw[15]=0; complete_rtc(raw);
    assert(phase==BUS_DISPLAY);
    advance(1); loop(); assert(!(PORTB&_BV(PB2)));
    advance(20); loop(); assert(display_result==DISPLAY_FAULT && calendar_ok && (PORTB&_BV(PB2)));
    loop(); assert(strstr(tx,"SPI fault"));
    advance(1000); loop(); complete_rtc(raw); complete_display(timeframe);
    assert(display_result==DISPLAY_SENT);
    navigate("40");
    sync_tests();
    navigate("41");
    brightness_tests();
    settings_integration();
    log_tests();
    override_tests();
    upload_tests();
    remote_event_tests();
    feedback_and_elapsed_tests();
    screen_delta_tests();
    startup_brightness_tests();
    printf("jlog-avr RTC, display, sync, schedule, EEPROM, activity logging, upload, override, retention, confirmation, physical/remote button, feedback expiry, screen deltas, elapsed intervals, LED, offline operation, errors and JAC reconnect passed (%s)\n",
           JAC_CLIENT_COMPACT?"Compact":"Verbose");
    return 0;
}
