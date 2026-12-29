/*
 * JAC - JSON Automation Console
 * File: main.c
 * Description: jlog-avr standalone RTC event logger and wireless export.
 * Author: Paul Duke
 * Created: 2026-12-20
 * SPDX-License-Identifier: MIT
 */
#include "clock-core.h"
#include "display-spi.h"
#include "TWI.h"
#include "jac-client.h"
#include "jac-uart.h"
#include <avr/io.h>
#include <avr/interrupt.h>
#include <avr/pgmspace.h>
#include <avr/eeprom.h>
#include <util/atomic.h>
#include <string.h>
#ifndef JLOG_EXTERNAL_EEPROM
#define JLOG_EXTERNAL_EEPROM 1
#endif
#if JLOG_EXTERNAL_EEPROM
#include "external-log.h"
#endif

#ifndef JCLOCK_I2C_HZ
#define JCLOCK_I2C_HZ 100000UL
#endif
/* Set to 0 for stock S7S firmware that writes brightness to EEPROM.
 * Live display preview requires the modified volatile-brightness firmware. */
#ifndef JLOG_LIVE_DISPLAY
#define JLOG_LIVE_DISPLAY 1
#endif
#if F_CPU % 64000UL == 0 && F_CPU / 64000UL >= 1 && F_CPU / 64000UL <= 256
#define TIMER0_COUNTS (F_CPU / 64000UL)
#define TIMER0_CLOCK (_BV(CS01) | _BV(CS00))
#elif F_CPU % 256000UL == 0 && F_CPU / 256000UL >= 1 && F_CPU / 256000UL <= 256
#define TIMER0_COUNTS (F_CPU / 256000UL)
#define TIMER0_CLOCK _BV(CS02)
#else
#error jclock requires an exact millisecond Timer0 tick
#endif

enum { ID_TIME=1, ID_RTC=2, ID_DISPLAY=3, ID_TEST=4, ID_SYNC=5, ID_SYNC_STATUS=6, ID_BRIGHT_STATUS=9, ID_AUTO=10, ID_12H=11, ID_DAY_TIME=12, ID_NIGHT_TIME=13,
       ID_DAY_LEVEL=14, ID_NIGHT_LEVEL=15, ID_SAVE=16, ID_SETTINGS=17, ID_MODE=18, ID_CURRENT_LEVEL=19, ID_LOG_STATUS=20, ID_LOG_COUNT=21, ID_LED_LEVEL=22, ID_UPLOAD_STATUS=23, ID_EEPROM=24, ID_CLEAR_STATUS=25,
       ID_CLOCK=40, ID_CONFIG=41, ID_LOG=42, ID_DIAG=43, ID_UPLOAD=44,
       ID_CLEAR=48, ID_CONFIRM=49, ID_CANCEL=50, ID_LED_NIGHT=51,
       ID_FORCE_DAY=53, ID_FORCE_NIGHT=54, ID_RECORD_EVENT=55 };
enum { PAGE_CLOCK, PAGE_SETTINGS, PAGE_LOG, PAGE_DIAG, PAGE_CONFIRM };
static uint8_t page;
enum { UPLOAD_IDLE, UPLOAD_ACTIVE, UPLOAD_SENT, UPLOAD_INTERRUPTED, UPLOAD_EMPTY };
static uint8_t upload_state;
#if JLOG_EXTERNAL_EEPROM
static uint16_t upload_count, upload_slot, upload_remaining;
#else
static uint8_t upload_count, upload_slot;
#endif
static uint32_t upload_stamp, upload_finished_at;
enum { BUS_IDLE, BUS_RTC, BUS_DISPLAY_NEEDED, BUS_DISPLAY, BUS_BRIGHTNESS, BUS_SYNC_WRITE, BUS_SYNC_READ, BUS_SYNC_CLEAR, BUS_SYNC_FINAL, BUS_EXTERNAL };
enum { SYNC_IDLE, SYNC_REQUEST, SYNC_WAIT, SYNC_QUEUED, SYNC_ACTIVE,
       SYNC_OK, SYNC_INVALID, SYNC_TIMEOUT, SYNC_CANCELLED, SYNC_IO, SYNC_VERIFY };
static volatile uint32_t ticks;
ISR(TIMER0_COMPA_vect) { ++ticks; }
static uint32_t millis(void)
{
    uint32_t n;
    ATOMIC_BLOCK(ATOMIC_RESTORESTATE) { n=ticks; }
    return n;
}

static ClockTime clock_time, sync_time;
static uint8_t sync_state, sync_fields;
static bool sync_bad;
static uint32_t sync_requested;
static TWI_result sync_result;
#if JLOG_EXTERNAL_EEPROM
static uint8_t bus_buffer[EXT_BUFFER], phase;
static ExtLog ext;
#define log_count (ext.count)
#else
static uint8_t bus_buffer[JCLOCK_RTC_BYTES], phase;
#endif
static TWI_result rtc_result, init_result;
static DisplayResult display_result, brightness_result;
static uint8_t last_frame[JCLOCK_DISPLAY_BYTES];
static bool frame_valid, brightness_pending, brightness_done;
static uint8_t brightness_requested, brightness_sent, brightness_inflight;
static bool brightness_known;
enum { PREVIEW_NONE, PREVIEW_DAY, PREVIEW_NIGHT };
static uint8_t display_preview;
static ClockSettings settings, draft, candidate;
/* Settings remain at EEPROM offset zero; never move when extending the log. */
static struct {
    uint8_t settings[JCLOCK_SETTINGS_BYTES];
    uint8_t log[JCLOCK_LOG_CAPACITY][JCLOCK_LOG_BYTES];
    uint8_t journal[4];
} ee_storage EEMEM;
/* Keep the update 08 persistent layout exactly 1024 bytes. */
typedef char eeprom_layout_unchanged[(sizeof ee_storage==1024u)?1:-1];
#define ee_settings (ee_storage.settings)
#define ee_log (ee_storage.log)
enum { LOG_IDLE, LOG_REQUEST, LOG_READING, LOG_SELECT, LOG_WRITING,
       LOG_JOURNAL, LOG_PURGE, LOG_PURGE_FINISH, LOG_PURGE_ERROR,
       LOG_OK, LOG_BAD_TIME, LOG_ERROR, LOG_CLEARED };
static uint8_t log_state;
static uint32_t log_stamp, button_changed, led_started;
#if !JLOG_EXTERNAL_EEPROM
static uint8_t log_slot, log_step, log_count, log_record[JCLOCK_LOG_BYTES];
static uint8_t purge_record[4], purge_index, purge_step, purge_byte;
static bool purge_append, purge_verify;
#define PURGE_DAY 0xA6u
#define PURGE_ALL 0xC3u
#endif
static bool button_raw, button_stable, button_armed;
static uint8_t led_pattern;
#define BUTTON_PRESS_MS 10UL
#define BUTTON_RELEASE_MS 100UL
static bool led_preview;
static uint32_t preview_started;
static uint8_t preview_level;
static uint8_t led_peak(uint8_t level)
{
    return (uint8_t)((uint16_t)level*255u/100u);
}
static uint8_t save_record[JCLOCK_SETTINGS_BYTES], save_step, save_seen, save_bad;
static uint8_t mode=255;
enum { FORCE_AUTO, FORCE_DAY, FORCE_NIGHT };
static uint8_t forced_mode;
static uint32_t forced_started;
#define MODE_PREVIEW_MS 2000UL
static bool settings_active, draft_changed_during_save;
static uint32_t save_started;
enum { SAVE_DEFAULT, SAVE_DIRTY, SAVE_REQUEST, SAVE_WAIT, SAVE_WRITING,
       SAVE_OK, SAVE_INVALID, SAVE_TIMEOUT, SAVE_ERROR };
static uint8_t save_state;
static bool rtc_done, display_done, calendar_ok, oscillator_stop;
static bool test_active, test_pending, ready, paint_pending, dirty;
static uint32_t last_cycle, last_probe, test_started, startup_started;
static bool startup_brightness_pending;

static void led_output(uint8_t duty)
{
    OCR1A=duty;
    TCCR1A=_BV(WGM10)|(duty?_BV(COM1A1):0);
}
static void log_finished(uint8_t state, uint32_t now)
{
    log_state=state; led_preview=false; led_pattern=state; led_started=now; dirty=true;
}
#define FEEDBACK_MS 5000UL
static void upload_finished(uint8_t state)
{
    upload_state=state; upload_finished_at=millis(); dirty=true;
}
/* Keep event failures visible; successful entries, clears and upload results expire. */
static void log_feedback_service(uint32_t now)
{
    if ((log_state==LOG_OK || log_state==LOG_CLEARED) && now-led_started>=FEEDBACK_MS) {
        log_state=LOG_IDLE; dirty=true;
    }
    if (upload_state>=UPLOAD_SENT && now-upload_finished_at>=FEEDBACK_MS) {
        upload_state=UPLOAD_IDLE; dirty=true;
    }
}
static ClockMode effective_mode(void)
{
    if (forced_mode==FORCE_DAY) return CLOCK_DAY;
    if (forced_mode==FORCE_NIGHT) return CLOCK_NIGHT;
    /* Auto is a live setting; other schedule parameters remain saved values. */
    ClockSettings active=settings;
    active.automatic=draft.automatic;
    return clock_mode(&active,&clock_time,calendar_ok&&!oscillator_stop);
}
static uint8_t effective_led_level(void)
{
    return effective_mode()==CLOCK_NIGHT?settings.led_night_level:settings.led_level;
}
/* Both the physical pushbutton and a connected JAC console use this path. */
static void request_event(void)
{
#if JLOG_EXTERNAL_EEPROM
    if (ext.state!=EXT_READY && ext.state!=EXT_FETCH && ext.state!=EXT_FETCHED) {
        if (ext.state==EXT_ERROR) log_finished(LOG_ERROR,millis());
        return;
    }
#endif
    if (log_state==LOG_IDLE || log_state>=LOG_OK) {
        log_state=LOG_REQUEST; led_preview=false; dirty=true;
        if (upload_state==UPLOAD_ACTIVE) upload_finished(UPLOAD_INTERRUPTED);
    }
}
static void button_service(uint32_t now)
{
    bool pressed=(PIND&_BV(PD2))==0;
    if (pressed!=button_raw) { button_raw=pressed; button_changed=now; }
    /* Fast make, slow break: a new event requires a fully debounced release. */
    uint32_t debounce=pressed?BUTTON_PRESS_MS:BUTTON_RELEASE_MS;
    if (now-button_changed>=debounce) {
        if (pressed!=button_stable) {
            button_stable=pressed;
            if (pressed) {
                if (button_armed) request_event();
                button_armed=false;
            }
        }
        if (!pressed) button_armed=true;
    }
    uint32_t elapsed=now-led_started;
    uint8_t duty=0;
    uint8_t peak=led_peak(effective_led_level());
    if (led_pattern==LOG_OK && elapsed<400UL) {
        uint16_t p=(uint16_t)elapsed;
        if (p<200) duty=(uint8_t)((uint16_t)peak*p/200u);
        else if (p<400) duty=(uint8_t)((uint16_t)peak*(400u-p)/200u);
    } else if (led_pattern==LOG_BAD_TIME && elapsed<600UL) {
        if (elapsed%200UL<100UL) duty=peak;
    } else if (led_pattern==LOG_ERROR && elapsed<2000UL) {
        if (elapsed%200UL<100UL) duty=peak;
    } else {
        led_pattern=LOG_IDLE;
        if (led_preview) {
            uint32_t age=now-preview_started;
            uint8_t p=led_peak(preview_level);
            if (age<1000UL) duty=p;
            else if (age<1400UL) duty=(uint8_t)((uint32_t)p*(1400UL-age)/400UL);
            else led_preview=false;
        }
    }
    led_output(duty);
}
static void log_capture(uint32_t now)
{
    if (log_state!=LOG_READING) return;
    if (!calendar_ok || oscillator_stop || !clock_timestamp(&clock_time,&log_stamp)) {
        log_finished(LOG_BAD_TIME,now); return;
    }
#if !JLOG_EXTERNAL_EEPROM
    clock_log_encode(log_stamp,log_record);
#endif
    log_state=LOG_SELECT;
}
#if !JLOG_EXTERNAL_EEPROM
static void log_count_records(void)
{
    uint8_t r[JCLOCK_LOG_BYTES]; uint32_t stamp;
    log_count=0;
    for (uint8_t i=0;i<JCLOCK_LOG_CAPACITY;++i) {
        eeprom_read_block(r,ee_log[i],sizeof r);
        if (clock_log_decode(r,&stamp)) ++log_count;
    }
}
/* Four spare EEPROM bytes journal destructive group operations. The operation
 * byte is committed last. Reboot resumes an interrupted purge before logging.
 * A new button event itself is not guaranteed to survive power loss. */
static uint8_t purge_checksum(const uint8_t *r)
{
    return (uint8_t)(0x5Au^r[0]^r[1]^r[3]);
}
static bool purge_valid(const uint8_t *r)
{
    uint16_t day=(uint16_t)r[0]|((uint16_t)r[1]<<8);
    return r[2]==purge_checksum(r) &&
        ((r[3]==PURGE_DAY && day<=36525u) || (r[3]==PURGE_ALL && day==0));
}
static void purge_begin(uint8_t op, int32_t day, bool append)
{
    uint16_t n=op==PURGE_ALL?0:(uint16_t)(day+1);
    purge_record[0]=(uint8_t)n; purge_record[1]=(uint8_t)(n>>8);
    purge_record[3]=op; purge_record[2]=purge_checksum(purge_record);
    purge_append=append; purge_step=purge_index=purge_byte=0; purge_verify=false;
    log_state=LOG_JOURNAL; dirty=true;
}
static bool log_read(uint8_t i, uint32_t *stamp)
{
    uint8_t r[JCLOCK_LOG_BYTES];
    eeprom_read_block(r,ee_log[i],sizeof r);
    return clock_log_decode(r,stamp);
}
static void log_service(uint32_t now)
{
    if (!eeprom_is_ready()) return;
    if (log_state==LOG_SELECT) {
        uint32_t oldest=UINT32_MAX;
        uint8_t free_slot=JCLOCK_LOG_CAPACITY;
        for (uint8_t i=0;i<JCLOCK_LOG_CAPACITY;++i) {
            uint32_t stamp;
            if (!log_read(i,&stamp)) { free_slot=i; break; }
            if (stamp<oldest) oldest=stamp;
        }
        if (free_slot==JCLOCK_LOG_CAPACITY) {
            purge_begin(PURGE_DAY,clock_log_day(oldest),true); return;
        }
        log_slot=free_slot; log_step=0; log_state=LOG_WRITING;
    }
    if (log_state==LOG_JOURNAL) {
        uint8_t *j=ee_storage.journal;
        if (purge_step==0) eeprom_update_byte(j+3,0);
        else if (purge_step<=3) eeprom_update_byte(j+purge_step-1,purge_record[purge_step-1]);
        else if (purge_step==4) eeprom_update_byte(j+3,purge_record[3]);
        else {
            uint8_t r[4]; eeprom_read_block(r,j,4);
            if (memcmp(r,purge_record,4)) { log_finished(LOG_PURGE_ERROR,now); return; }
            log_state=LOG_PURGE;
        }
        ++purge_step; return;
    }
    if (log_state==LOG_PURGE && purge_record[3]==PURGE_ALL) {
        /* Explicit clear overwrites timestamp payloads too. Tag first; resume
         * safely even if a record was already invalid at interruption. */
        while (purge_index<JCLOCK_LOG_CAPACITY) {
            uint8_t n=purge_byte?purge_byte-1u:4u, v;
            eeprom_read_block(&v,ee_log[purge_index]+n,1);
            if (purge_verify && v!=0xFF) { log_finished(LOG_PURGE_ERROR,now); return; }
            if (v!=0xFF) {
                eeprom_update_byte(ee_log[purge_index]+n,0xFF);
                purge_verify=true; return;
            }
            purge_verify=false;
            if (++purge_byte==JCLOCK_LOG_BYTES) { purge_byte=0; ++purge_index; }
        }
        eeprom_update_byte(ee_storage.journal+3,0);
        log_state=LOG_PURGE_FINISH; return;
    }
    if (log_state==LOG_PURGE) {
        if (purge_verify) {
            uint8_t r[JCLOCK_LOG_BYTES];
            eeprom_read_block(r,ee_log[purge_index],sizeof r);
            if (r[4]!=0) { log_finished(LOG_PURGE_ERROR,now); return; }
            purge_verify=false; ++purge_index;
        }
        int32_t day=(int32_t)((uint16_t)purge_record[0]|((uint16_t)purge_record[1]<<8))-1;
        while (purge_index<JCLOCK_LOG_CAPACITY) {
            uint32_t stamp;
            if (log_read(purge_index,&stamp) &&
                (purge_record[3]==PURGE_ALL || clock_log_day(stamp)==day)) {
                eeprom_update_byte(ee_log[purge_index]+4,0); purge_verify=true; return;
            }
            ++purge_index;
        }
        eeprom_update_byte(ee_storage.journal+3,0);
        log_state=LOG_PURGE_FINISH; return;
    }
    if (log_state==LOG_PURGE_FINISH) {
        uint8_t op; eeprom_read_block(&op,ee_storage.journal+3,1);
        if (op!=0) { log_finished(LOG_PURGE_ERROR,now); return; }
        log_count_records();
        if (purge_append) log_state=LOG_SELECT;
        else log_finished(purge_record[3]==PURGE_ALL?LOG_CLEARED:LOG_IDLE,now);
        return;
    }
    if (log_state!=LOG_WRITING) return;
    /* Invalidate first, write timestamp bytes, commit checksum last. */
    if (log_step==0) eeprom_update_byte(ee_log[log_slot]+4,0);
    else if (log_step<=4) eeprom_update_byte(ee_log[log_slot]+log_step-1,log_record[log_step-1]);
    else if (log_step==5) eeprom_update_byte(ee_log[log_slot]+4,log_record[4]);
    else {
        uint8_t r[JCLOCK_LOG_BYTES];
        eeprom_read_block(r,ee_log[log_slot],sizeof r);
        log_count_records();
        log_finished(!memcmp(r,log_record,sizeof r)?LOG_OK:LOG_ERROR,now); return;
    }
    ++log_step;
}

#else
static void log_service(uint32_t now)
{
    if (ext.state==EXT_FETCHED && upload_state!=UPLOAD_ACTIVE) ext.state=EXT_READY;
    if (ext.state==EXT_ERROR) {
        if (log_state==LOG_WRITING || log_state==LOG_SELECT) log_finished(LOG_ERROR,now);
        else if (log_state==LOG_PURGE) log_finished(LOG_PURGE_ERROR,now);
        if (upload_state==UPLOAD_ACTIVE) upload_finished(UPLOAD_INTERRUPTED);
        return;
    }
    if (ext.state!=EXT_READY) return;
    if (log_state==LOG_SELECT) {
        ext_append(&ext,log_stamp); log_state=LOG_WRITING;
    } else if (log_state==LOG_WRITING) log_finished(LOG_OK,now);
    else if (log_state==LOG_PURGE) log_finished(LOG_CLEARED,now);
}
#endif

static void queue_brightness(uint8_t level)
{
    brightness_requested=level;
    if (phase==BUS_BRIGHTNESS)
        brightness_pending=brightness_inflight!=level;
    else
        brightness_pending=!brightness_known || brightness_sent!=level;
    if (brightness_pending || phase==BUS_BRIGHTNESS) brightness_done=false;
    dirty=true;
}

static void apply_mode(void)
{
    ClockMode next=effective_mode();
    if (mode==(uint8_t)next) return;
    mode=(uint8_t)next; display_preview=PREVIEW_NONE; dirty=true;
    queue_brightness(next==CLOCK_NIGHT?settings.night_level:settings.day_level);
}

/* The display controller powers up independently. SPI completion is not
 * an acknowledgement; reassert the desired brightness after startup test. */
static void startup_brightness_service(uint32_t now)
{
    if (!startup_brightness_pending || test_active || now-startup_started<3000UL) return;
    startup_brightness_pending=false;
    if (settings_active || mode!=255 || display_preview!=PREVIEW_NONE) {
        if (mode==255 && display_preview==PREVIEW_NONE) apply_mode();
        brightness_known=false;
        queue_brightness(brightness_requested);
    }
}
static void cancel_display_preview(void)
{
    if (display_preview==PREVIEW_NONE) return;
    mode=255;
    apply_mode();
}

static void schedule_check(void)
{
    if (settings_active || forced_mode!=FORCE_AUTO || mode!=255) apply_mode();
}
static void select_mode(uint8_t selection)
{
    forced_mode=selection;
    forced_started=millis();
    mode=255;
    apply_mode();
    if (log_state==LOG_IDLE || log_state>=LOG_OK) {
        preview_level=effective_led_level();
        preview_started=millis(); led_preview=true;
    }
}

static void mode_preview_service(uint32_t now)
{
    if (draft.automatic && forced_mode!=FORCE_AUTO && now-forced_started>=MODE_PREVIEW_MS) {
        forced_mode=FORCE_AUTO; mode=255; apply_mode();
    }
}
static void select_auto(bool on)
{
    if (draft.automatic==on) return;
    /* Switching off freezes the currently selected day/night mode. */
    ClockMode prior=effective_mode();
    draft.automatic=on;
    forced_mode=on?FORCE_AUTO:prior==CLOCK_NIGHT?FORCE_NIGHT:FORCE_DAY;
    mode=255; apply_mode();
}

static void save_finished(bool ok)
{
    save_state=ok?(draft_changed_during_save?SAVE_DIRTY:SAVE_OK):SAVE_ERROR; dirty=true;
    if (!ok) return;
    settings=candidate; settings_active=true; mode=255;
    schedule_check(); frame_valid=false; last_cycle=millis()-1000UL;
}

static void save_service(uint32_t now)
{
    if (save_state==SAVE_WAIT) {
        if (now-save_started>=3000UL) { save_state=SAVE_TIMEOUT; dirty=true; return; }
        if (save_seen!=3 || !eeprom_is_ready()) return;
        if (save_bad || !clock_settings_encode(&candidate,save_record)) {
            save_state=SAVE_INVALID; dirty=true; return;
        }
        uint8_t prior[JCLOCK_SETTINGS_BYTES];
        eeprom_read_block(prior,ee_settings,sizeof prior);
        if (!memcmp(prior,save_record,sizeof prior)) { save_finished(true); return; }
        save_state=SAVE_WRITING; save_step=0; dirty=true;
    }
    if (save_state!=SAVE_WRITING || !eeprom_is_ready()) return;
    /* Invalidate first, write data/CRC, commit last. One byte per service. */
    if (save_step==0) eeprom_update_byte(ee_settings,0);
    else if (save_step<JCLOCK_SETTINGS_BYTES) eeprom_update_byte(ee_settings+save_step,save_record[save_step]);
    else if (save_step==JCLOCK_SETTINGS_BYTES) eeprom_update_byte(ee_settings,JCLOCK_SETTINGS_MAGIC);
    else {
        uint8_t verify[JCLOCK_SETTINGS_BYTES];
        eeprom_read_block(verify,ee_settings,sizeof verify);
        save_finished(!memcmp(verify,save_record,sizeof verify)); return;
    }
    ++save_step;
}

static void sync_finish(uint8_t state)
{
    if (sync_state==SYNC_ACTIVE && state!=SYNC_OK) calendar_ok=false;
    sync_state=state; phase=BUS_IDLE; dirty=true;
    last_cycle=millis()-1000UL;
}

static void sync_complete(TWI_result result, uint16_t count)
{
    if (result!=TWI_SUCCESS) { sync_result=result; sync_finish(SYNC_IO); return; }
    if (phase==BUS_SYNC_WRITE) { phase=BUS_SYNC_READ; return; }
    if (phase==BUS_SYNC_CLEAR) { phase=BUS_SYNC_FINAL; return; }
    ClockTime actual;
    if (count!=JCLOCK_RTC_BYTES || !clock_decode(bus_buffer,&actual) ||
        !clock_matches(&sync_time,&actual)) { sync_finish(SYNC_VERIFY); return; }
    if (phase==BUS_SYNC_READ) {
        /* Preserve 32kHz/temperature configuration and both W0C alarm flags. */
        bus_buffer[0]=0x0F;
        bus_buffer[1]=(bus_buffer[0x0F]&0x78u)|0x03u;
        phase=BUS_SYNC_CLEAR;
    } else if (bus_buffer[0x0F]&0x80u) sync_finish(SYNC_VERIFY);
    else {
        clock_time=actual;
        rtc_done=calendar_ok=true; oscillator_stop=false; rtc_result=TWI_SUCCESS;
        test_active=false;
        sync_finish(SYNC_OK);
    }
}

static void bus_complete(uint8_t address, TWI_result result, uint16_t count)
{
#if JLOG_EXTERNAL_EEPROM
    if (address==EXT_ADDRESS && phase==BUS_EXTERNAL) {
        ext_complete(&ext,bus_buffer,result,count,millis());
        phase=BUS_IDLE;
        if (ext.state==EXT_READY || ext.state==EXT_ERROR) dirty=true;
        return;
    }
#endif
    if (address!=JCLOCK_RTC_ADDRESS) return;
    if (phase>=BUS_SYNC_WRITE) { sync_complete(result,count); return; }
    if (phase==BUS_RTC) {
        rtc_done=true;
        if (result==TWI_SUCCESS && count!=JCLOCK_RTC_BYTES)
            result=TWI_UNEXPECTED_STATUS;
        rtc_result=result;
        calendar_ok=false; oscillator_stop=false;
        if (result==TWI_SUCCESS) {
            oscillator_stop=(bus_buffer[0x0F]&0x80u)!=0;
            calendar_ok=clock_decode(bus_buffer,&clock_time);
        }
        schedule_check();
        log_capture(millis());
        phase=BUS_DISPLAY_NEEDED;
    }
}

static void bus_step(uint32_t now)
{
    if (TWI_busy()) return;
    if (phase==BUS_IDLE && sync_state==SYNC_QUEUED) {
        if (!clock_encode(&sync_time,bus_buffer)) { sync_finish(SYNC_INVALID); return; }
        sync_state=SYNC_ACTIVE; phase=BUS_SYNC_WRITE;
        TWI_result r=init_result;
        if (r==TWI_SUCCESS) r=TWI_master_start_write(JCLOCK_RTC_ADDRESS,8,now);
        if (r!=TWI_SUCCESS) sync_complete(r,0);
    } else if (phase==BUS_SYNC_READ || phase==BUS_SYNC_FINAL) {
        bus_buffer[0]=0;
        TWI_result r=TWI_master_start_write_then_read(JCLOCK_RTC_ADDRESS,1,JCLOCK_RTC_BYTES,now);
        if (r!=TWI_SUCCESS) sync_complete(r,0);
    } else if (phase==BUS_SYNC_CLEAR) {
        TWI_result r=TWI_master_start_write(JCLOCK_RTC_ADDRESS,2,now);
        if (r!=TWI_SUCCESS) sync_complete(r,0);
    } else if (phase==BUS_IDLE && brightness_pending && log_state!=LOG_REQUEST) {
        brightness_pending=false;
        brightness_inflight=brightness_requested;
        bus_buffer[0]=0x7A;
        bus_buffer[1]=(uint8_t)(254u-((uint16_t)brightness_requested*254u+50u)/100u);
        phase=BUS_BRIGHTNESS;
        display_spi_start_brightness(bus_buffer,now);
    } else if (phase==BUS_IDLE && (log_state==LOG_REQUEST || now-last_cycle>=1000UL)) {
        last_cycle=now; bus_buffer[0]=0;
        phase=BUS_RTC;
        if (log_state==LOG_REQUEST) log_state=LOG_READING;
        TWI_result r=init_result;
        if (r==TWI_SUCCESS) r=TWI_master_start_write_then_read(
            JCLOCK_RTC_ADDRESS,1,JCLOCK_RTC_BYTES,now);
        if (r!=TWI_SUCCESS) bus_complete(JCLOCK_RTC_ADDRESS,r,0);
    } else if (phase==BUS_DISPLAY_NEEDED) {
        bool testing=test_active && now-test_started<3000UL;
        clock_display_frame(&clock_time,calendar_ok&&!oscillator_stop,
                            testing,settings.twelve_hour,bus_buffer);
#if JLOG_EXTERNAL_EEPROM
        /* Blink a recognizable alive pattern when RTC is not usable. */
        if (!testing && (!calendar_ok || oscillator_stop) && (now/1000UL)%2u==0)
            memset(bus_buffer+1,'-',4);
#endif
        if (frame_valid && !memcmp(last_frame,bus_buffer,JCLOCK_DISPLAY_BYTES)) {
            phase=BUS_IDLE; dirty=true; return;
        }
        phase=BUS_DISPLAY;
        display_spi_start(bus_buffer,now);
    } else if (phase==BUS_DISPLAY) {
        display_result=display_spi_poll(now);
        if (display_result!=DISPLAY_BUSY) {
            frame_valid=display_result==DISPLAY_SENT;
            if (frame_valid) memcpy(last_frame,bus_buffer,JCLOCK_DISPLAY_BYTES);
            display_done=true; phase=BUS_IDLE; dirty=true;
        }
    } else if (phase==BUS_BRIGHTNESS) {
        brightness_result=display_spi_poll(now);
        if (brightness_result!=DISPLAY_BUSY) {
            brightness_known=brightness_result==DISPLAY_SENT;
            if (brightness_known) brightness_sent=brightness_inflight;
            brightness_done=true; phase=BUS_IDLE; dirty=true;
            frame_valid=false; last_cycle=now-1000UL;
        }
#if JLOG_EXTERNAL_EEPROM
    } else if (phase==BUS_IDLE) {
        uint8_t old=ext.state;
        if (init_result!=TWI_SUCCESS) ext.state=EXT_ERROR;
        else if (ext_step(&ext,bus_buffer,now)) phase=BUS_EXTERNAL;
        if (old!=ext.state) dirty=true;
#endif
    }
}

static const char *status_text(TWI_result r)
{
    switch (r) {
    case TWI_SUCCESS: return PSTR("OK");
    case TWI_ADDRESS_NACK: return PSTR("Address NACK");
    case TWI_DATA_NACK: return PSTR("Data NACK");
    case TWI_ARBITRATION_LOST: return PSTR("Arbitration lost");
    case TWI_BUS_ERROR: return PSTR("Bus error");
    case TWI_TIMEOUT: return PSTR("Timeout");
    case TWI_UNEXPECTED_STATUS: return PSTR("Unexpected status");
    case TWI_BUSY: return PSTR("Busy");
    default: return PSTR("Invalid configuration");
    }
}
static const char *sync_text(void)
{
    switch (sync_state) {
    case SYNC_REQUEST: case SYNC_WAIT: return PSTR("Waiting for console time");
    case SYNC_QUEUED: case SYNC_ACTIVE: return PSTR("Synchronizing");
    case SYNC_OK: return PSTR("Synchronized - verified");
    case SYNC_INVALID: return PSTR("Invalid console date/time");
    case SYNC_TIMEOUT: return PSTR("Console time request timed out");
    case SYNC_CANCELLED: return PSTR("Synchronization cancelled");
    case SYNC_IO: return status_text(sync_result);
    case SYNC_VERIFY: return PSTR("RTC verification failed");
    default: return PSTR("Not synchronized this session");
    }
}
static const char *settings_text(void)
{
    switch (save_state) {
    case SAVE_DIRTY: return PSTR("Unsaved changes");
    case SAVE_REQUEST: case SAVE_WAIT: case SAVE_WRITING: return PSTR("Saving settings");
    case SAVE_OK: return PSTR("Settings saved");
    case SAVE_INVALID: return PSTR("Invalid times - use distinct HH:MM");
    case SAVE_TIMEOUT: return PSTR("Settings request timed out");
    case SAVE_ERROR: return PSTR("EEPROM verification failed");
    default: return settings_active?PSTR("Saved settings loaded"):PSTR("Defaults - press Save Settings");
    }
}
static const char *mode_text(void)
{
    if (display_preview==PREVIEW_DAY) return PSTR("Preview: day brightness");
    if (display_preview==PREVIEW_NIGHT) return PSTR("Preview: night brightness");
    if (forced_mode==FORCE_DAY) return draft.automatic?PSTR("Day (2 s preview)"):PSTR("Day (manual)");
    if (forced_mode==FORCE_NIGHT) return draft.automatic?PSTR("Night (2 s preview)"):PSTR("Night (manual)");
    if (!settings_active && mode==255) return PSTR("Defaults - schedule not saved");
    switch (mode) {
    case CLOCK_DAY: return PSTR("Day");
    case CLOCK_NIGHT: return PSTR("Night");
    case CLOCK_FALLBACK: return PSTR("Day - RTC not set");
    case CLOCK_FIXED: return PSTR("Day (manual)");
    default: return PSTR("Waiting for RTC");
    }
}
static void percent_text(uint8_t n, char text[5])
{
    uint8_t i=0;
    if (n==100) text[i++]='1';
    if (n>=10) text[i++]=(char)('0'+(n/10u)%10u);
    text[i++]=(char)('0'+n%10u); text[i++]='%'; text[i]=0;
}
static bool send(void)
{
    bool ok=jac_send()==0;
    jac_poll(); button_service(millis()); return ok;
}
static void line(void) { if (ready && !paint_pending) { jac_newline(); send(); } }
static void label(const char *text)
{
    if (!ready || paint_pending) return;
    jac_addtext_P(0,text); jac_weight(1); send(); line();
}
static void value(uint16_t id)
{
    if (!ready || paint_pending) return;
    jac_addtext_P(id,PSTR("Waiting")); jac_weight(1);
    jac_gravity_P(JAC_CENTER); jac_size_P(JAC_LARGE); send(); line();
}

/* Cache only the visible dynamic fields, not entire screen text. All _P
 * values are immutable flash strings; the three RAM values are short
 * formatted strings. A fresh paint invalidates everything. */
static const char *shown_p[ID_CLEAR_STATUS+1];
static char shown_time[20], shown_level[5], shown_count[5];
static void invalidate_values(void)
{
    memset(shown_p,0,sizeof shown_p);
    shown_time[0]=shown_level[0]=shown_count[0]=0;
}
static void set_p(uint16_t id,const char *p)
{
    if (!ready || paint_pending || shown_p[id]==p) return;
    if (jac_settext_P(id,p) || !send()) { dirty=true; return; }
    shown_p[id]=p;
}
static void set_s(uint16_t id,const char *p)
{
    if (!ready || paint_pending) return;
    char *prior=id==ID_TIME?shown_time:id==ID_CURRENT_LEVEL?shown_level:shown_count;
    if (!shown_p[id] && !strcmp(prior,p)) return;
    if (jac_settext(id,p) || !send()) { dirty=true; return; }
    shown_p[id]=NULL; strcpy(prior,p);
}
static void number_text(uint16_t n,char *p)
{
    if (n>=1000) *p++=(char)('0'+n/1000u);
    if (n>=100) *p++=(char)('0'+n/100u%10u);
    if (n>=10) *p++=(char)('0'+n/10u%10u);
    *p++=(char)('0'+n%10u); *p=0;
}
static const char *log_status(void)
{
#if JLOG_EXTERNAL_EEPROM
    if (ext.state==EXT_ERROR && log_state!=LOG_PURGE_ERROR) return PSTR("24LC256 I2C or verification error - restart");
    if (ext.state<EXT_READY) return log_state==LOG_PURGE?PSTR("Erasing memory..."):PSTR("Initializing external log");
#endif
    switch (log_state) {
    case LOG_OK: return PSTR("Entry saved");
    case LOG_BAD_TIME: return PSTR("Not logged - invalid RTC");
    case LOG_ERROR: return PSTR("Log EEPROM verification failed");
    case LOG_PURGE_ERROR: return PSTR("Log erase failed - restart to retry");
    case LOG_CLEARED: return PSTR("Log cleared");
    case LOG_IDLE: return PSTR("");
    case LOG_JOURNAL: case LOG_PURGE: case LOG_PURGE_FINISH: return PSTR("Removing log records");
    default: return PSTR("Logging");
    }
}
/* Keep the clear status next to its own button, not Record Event. */
static bool clearing_status(void)
{
    return log_state==LOG_JOURNAL || log_state==LOG_PURGE ||
        log_state==LOG_PURGE_FINISH || log_state==LOG_PURGE_ERROR ||
        log_state==LOG_CLEARED;
}
static const char *clear_status(void)
{
    if (log_state==LOG_CLEARED) return PSTR("Log cleared");
    if (log_state==LOG_PURGE_ERROR) return PSTR("Erase failed - restart to retry");
    if (clearing_status()) return PSTR("Erasing memory...");
    return PSTR("");
}
static bool log_busy(void)
{
#if JLOG_EXTERNAL_EEPROM
    if (ext.state<EXT_READY || ext.state==EXT_ERROR) return true;
#endif
    return log_state!=LOG_IDLE && log_state<LOG_OK;
}
static const char *upload_status(void)
{
    switch (upload_state) {
    case UPLOAD_ACTIVE: return PSTR("Uploading...");
    case UPLOAD_SENT: return PSTR("Data sent - check Application Log");
    case UPLOAD_INTERRUPTED: return PSTR("Upload interrupted - clear console log and retry");
    case UPLOAD_EMPTY: return PSTR("No stored records");
    default: return PSTR("");
    }
}
/* Hours are not modulo 24; uint32_t seconds needs at most seven hour digits. */
static char *elapsed_text(uint32_t seconds, char *p)
{
    uint32_t hours=seconds/3600UL;
    uint8_t minutes=(uint8_t)(seconds/60UL%60UL);
    uint8_t secs=(uint8_t)(seconds%60UL);
    char digits[7]; uint8_t n=0;
    do { digits[n++]=(char)('0'+hours%10UL); hours/=10UL; } while (hours);
    if (n==1) digits[n++]='0';
    while (n) *p++=digits[--n];
    *p++=':'; *p++=(char)('0'+minutes/10u); *p++=(char)('0'+minutes%10u);
    *p++=':'; *p++=(char)('0'+secs/10u); *p++=(char)('0'+secs%10u);
    *p=0; return p;
}
/* One sorted timestamp per service; slot breaks ties. Never write EEPROM.
 * A new event interrupts the upload instead of changing the scanned ledger. */
#if !JLOG_EXTERNAL_EEPROM
static void upload_service(void)
{
    if (upload_state!=UPLOAD_ACTIVE) return;
    if (!ready || page!=PAGE_LOG || log_busy()) {
        upload_finished(UPLOAD_INTERRUPTED); return;
    }
    if (!eeprom_is_ready()) return;
    uint32_t best=UINT32_MAX; uint8_t slot=JCLOCK_LOG_CAPACITY;
    for (uint8_t i=0;i<JCLOCK_LOG_CAPACITY;++i) {
        uint32_t stamp;
        if (!log_read(i,&stamp)) continue;
        if (upload_count && (stamp<upload_stamp || (stamp==upload_stamp && i<=upload_slot))) continue;
        if (stamp<best || (stamp==best && i<slot)) { best=stamp; slot=i; }
    }
    if (slot==JCLOCK_LOG_CAPACITY) {
        upload_finished(upload_count?UPLOAD_SENT:UPLOAD_EMPTY); return;
    }
    ClockTime t; char text[36];
    if (!clock_from_timestamp(best,&t)) { upload_finished(UPLOAD_INTERRUPTED); return; }
    clock_format(&t,text); text[19]=','; text[20]=' ';
    char *end=elapsed_text(upload_count?best-upload_stamp:0,text+21);
    *end++='\n'; *end=0;
    if (jac_logwrite(text) || jac_send()) { upload_finished(UPLOAD_INTERRUPTED); return; }
    upload_stamp=best; upload_slot=slot; ++upload_count;
    jac_poll(); button_service(millis());
}
#else
static void upload_service(void)
{
    if (upload_state!=UPLOAD_ACTIVE) return;
    if (!ready || page!=PAGE_LOG || log_busy()) {
        upload_finished(UPLOAD_INTERRUPTED); return;
    }
    if (ext.state==EXT_FETCHED) {
        ext.state=EXT_READY;
        if (ext.valid) {
            uint32_t best=ext.stamp;
            ClockTime t; char text[36];
            if (!clock_from_timestamp(best,&t)) { upload_finished(UPLOAD_INTERRUPTED); return; }
            clock_format(&t,text); text[19]=','; text[20]=' ';
            char *end=elapsed_text(upload_count && best>=upload_stamp?best-upload_stamp:0,text+21);
            *end++='\n'; *end=0;
            if (jac_logwrite(text) || jac_send()) { upload_finished(UPLOAD_INTERRUPTED); return; }
            upload_stamp=best; ++upload_count;
            jac_poll(); button_service(millis());
            if (upload_state!=UPLOAD_ACTIVE) return;
        }
    }
    if (ext.state!=EXT_READY) return;
    if (upload_count==log_count || !upload_remaining) {
        upload_finished(upload_count==log_count?(upload_count?UPLOAD_SENT:UPLOAD_EMPTY):UPLOAD_INTERRUPTED);
        return;
    }
    ext_fetch(&ext,upload_slot); upload_slot=ext_next(upload_slot); --upload_remaining;
}
#endif

static void update(void)
{
    if (!ready) return;
    dirty=false;
    if (page==PAGE_CLOCK) {
        if (rtc_done && rtc_result==TWI_SUCCESS && calendar_ok) {
            char date[20]; clock_format(&clock_time,date); set_s(ID_TIME,date);
        } else set_p(ID_TIME,PSTR("Time unavailable"));
        set_p(ID_RTC,init_result!=TWI_SUCCESS?status_text(init_result):
            !rtc_done?PSTR("Waiting"):
            rtc_result!=TWI_SUCCESS?status_text(rtc_result):
            oscillator_stop?PSTR("OK - oscillator stop flag set"):
            !calendar_ok?PSTR("OK - invalid calendar"):PSTR("OK - calendar valid"));
        set_p(ID_SYNC_STATUS,sync_text());
        set_p(ID_MODE,mode_text());
        if (brightness_known) { char pct[5]; percent_text(brightness_sent,pct); set_s(ID_CURRENT_LEVEL,pct); }
        else set_p(ID_CURRENT_LEVEL,PSTR("Unknown"));
        char count[5]; number_text(log_count,count); set_s(ID_LOG_COUNT,count);
        set_p(ID_LOG_STATUS,log_status());
    } else if (page==PAGE_SETTINGS) {
        set_p(ID_BRIGHT_STATUS,(brightness_pending || phase==BUS_BRIGHTNESS)?PSTR("Applying brightness"):
            brightness_done?
            (brightness_result==DISPLAY_SENT?PSTR("Brightness sent - check display"):PSTR("Brightness SPI fault")):
            PSTR("Not applied"));
        set_p(ID_MODE,mode_text());
        if (brightness_known) { char pct[5]; percent_text(brightness_sent,pct); set_s(ID_CURRENT_LEVEL,pct); }
        else set_p(ID_CURRENT_LEVEL,PSTR("Unknown"));
        set_p(ID_SETTINGS,settings_text());
    } else if (page==PAGE_DIAG) {
#if JLOG_EXTERNAL_EEPROM
        set_p(ID_EEPROM,ext.state==EXT_ERROR?PSTR("I2C or verification error"):
            ext.state<EXT_READY?(clearing_status()?PSTR("Erasing memory..."):PSTR("Initializing")):PSTR("OK"));
#endif
        set_p(ID_DISPLAY,!display_done?PSTR("Waiting"):display_result==DISPLAY_FAULT?PSTR("SPI fault"):PSTR("SPI sent - check display"));
        set_p(ID_RTC,init_result!=TWI_SUCCESS?status_text(init_result):!rtc_done?PSTR("Waiting"):rtc_result!=TWI_SUCCESS?status_text(rtc_result):oscillator_stop?PSTR("OK - oscillator stop flag set"):PSTR("OK"));
    } else if (page==PAGE_LOG) {
        char count[5]; number_text(log_count,count); set_s(ID_LOG_COUNT,count);
        set_p(ID_LOG_STATUS,clearing_status()?PSTR(""):log_status());
        set_p(ID_UPLOAD_STATUS,upload_status());
        set_p(ID_CLEAR_STATUS,clear_status());
    }
}
static void slider(uint16_t id,uint8_t level)
{
    if (!ready || paint_pending) return;
    jac_addseek(id); jac_min(0); jac_max(100); jac_level(level);
#if JLOG_LIVE_DISPLAY
    jac_live_P(JAC_ON); jac_rate(10);
#else
    jac_live_P(JAC_OFF);
#endif
    jac_weight(1); send(); line();
}
static void led_slider(uint16_t id,uint8_t level)
{
    if (!ready || paint_pending) return;
    jac_addseek(id); jac_min(1); jac_max(100); jac_level(level);
    jac_live_P(JAC_ON); jac_rate(10); jac_weight(1); send(); line();
}
static void schedule_edit(uint16_t id,uint16_t minutes)
{
    if (!ready || paint_pending) return;
    char text[6]; clock_format_hhmm(minutes,text);
    jac_addedit(id,text); jac_length(5); jac_weight(1); send(); line();
}
static void settings_switch(uint16_t id,const char *text,bool on)
{
    if (!ready || paint_pending) return;
    jac_addswitch_P(id,text); jac_state_P(on?JAC_ON:JAC_OFF); jac_weight(1); send(); line();
}

static void button(uint16_t id,const char *name)
{
    if (ready && !paint_pending) {
        jac_addbutton_P(id,name); jac_weight(1);
        if (id>=ID_CLOCK && id<=ID_DIAG && page==(uint8_t)(id-ID_CLOCK)) {
            jac_bgcolor_P(PSTR("2459A6")); jac_fgcolor_P(PSTR("FFFFFF"));
        }
        send();
    }
}
static void buttons(uint16_t a,const char *an,uint16_t b,const char *bn)
{
    button(a,an); button(b,bn); line();
}
static void paint(void)
{
    invalidate_values();
    jac_settitle_P(PSTR("jlog-avr")); send();
    if (!ready) return;
    jac_blank(); send();
    if (!ready) return;
    if (page!=PAGE_CONFIRM) {
        buttons(ID_CLOCK,PSTR("Clock"),ID_CONFIG,PSTR("Settings"));
        buttons(ID_LOG,PSTR("Activity Log"),ID_DIAG,PSTR("Diagnostics"));
    }
    if (!ready) return;
    if (page==PAGE_CLOCK) {
        label(PSTR("RTC date and time (local)")); value(ID_TIME);
        value(ID_RTC);
        button(ID_SYNC,PSTR("Synchronize Clock")); line();
        value(ID_SYNC_STATUS);
        label(PSTR("Brightness mode / display level")); value(ID_MODE); value(ID_CURRENT_LEVEL);
#if JLOG_EXTERNAL_EEPROM
        label(PSTR("Stored records (maximum 4088)"));
#else
        label(PSTR("Stored records (maximum 202)"));
#endif
        value(ID_LOG_COUNT);
        button(ID_RECORD_EVENT,PSTR("Record Event")); line(); value(ID_LOG_STATUS);
    } else if (page==PAGE_SETTINGS) {
        value(ID_BRIGHT_STATUS);
        value(ID_MODE); value(ID_CURRENT_LEVEL);
        settings_switch(ID_AUTO,PSTR("Automatic day/night"),draft.automatic);
        buttons(ID_FORCE_DAY,PSTR("Day"),ID_FORCE_NIGHT,PSTR("Night"));
        settings_switch(ID_12H,PSTR("12-hour display (right dot = PM)"),draft.twelve_hour);
        label(PSTR("Day starts (HH:MM)")); schedule_edit(ID_DAY_TIME,draft.day_start);
        label(PSTR("Day brightness (%)")); slider(ID_DAY_LEVEL,draft.day_level);
        label(PSTR("Night starts (HH:MM)")); schedule_edit(ID_NIGHT_TIME,draft.night_start);
        label(PSTR("Night brightness (%)")); slider(ID_NIGHT_LEVEL,draft.night_level);
        label(PSTR("Day confirmation LED (%)")); led_slider(ID_LED_LEVEL,draft.led_level);
        label(PSTR("Night confirmation LED (%)")); led_slider(ID_LED_NIGHT,draft.led_night_level);
        button(ID_SAVE,PSTR("Save Settings")); line(); value(ID_SETTINGS);
    } else if (page==PAGE_LOG) {
#if JLOG_EXTERNAL_EEPROM
        label(PSTR("Stored records (maximum 4088)"));
#else
        label(PSTR("Stored records (maximum 202)"));
#endif
        value(ID_LOG_COUNT);
        button(ID_RECORD_EVENT,PSTR("Record Event")); line(); value(ID_LOG_STATUS);
        button(ID_UPLOAD,PSTR("Upload Data")); line(); value(ID_UPLOAD_STATUS);
        button(ID_CLEAR,PSTR("Clear Stored Data")); line();
        if (ready && !paint_pending) {
            /* Initial text is sent before the first EEPROM operation. */
            const char *initial=clear_status();
            jac_addtext_P(ID_CLEAR_STATUS,initial); jac_weight(1);
            jac_gravity_P(JAC_CENTER); jac_size_P(JAC_LARGE);
            if (send() && ready && !paint_pending) shown_p[ID_CLEAR_STATUS]=initial;
            line();
        }
    } else if (page==PAGE_DIAG) {
        label(PSTR("DS3232N - I2C 0x68")); value(ID_RTC);
        label(PSTR("S7S display - SPI")); value(ID_DISPLAY);
        button(ID_TEST,PSTR("Display test (12:34)")); line();
        label(PSTR("ATmega328P - 16 MHz / 115200"));
#if JLOG_EXTERNAL_EEPROM
        label(PSTR("24LC256 - I2C 0x50")); value(ID_EEPROM);
        label(PSTR("jlog - Update 19"));
#else
        label(PSTR("jlog - Update 17"));
#endif
    } else {
        label(PSTR("Erase all activity records? Settings and clock will be preserved."));
        buttons(ID_CANCEL,PSTR("Cancel"),ID_CONFIRM,PSTR("Erase log"));
    }
    update();
}

static void sync_field(uint8_t field, const char *value)
{
    uint16_t n=0;
    if (!value || !*value || field<JAC_YEAR || field>JAC_WEEKDAY) { sync_bad=true; return; }
    for (;*value;++value) {
        if (*value<'0' || *value>'9' || n>999u) { sync_bad=true; return; }
        n=(uint16_t)(n*10u+(*value-'0'));
    }
    if (field!=JAC_YEAR && n>255u) { sync_bad=true; return; }
    switch (field) {
    case JAC_YEAR: sync_time.year=n; break;
    case JAC_MONTH: sync_time.month=(uint8_t)n; break;
    case JAC_DAY: sync_time.day=(uint8_t)n; break;
    case JAC_HOUR: sync_time.hour=(uint8_t)n; break;
    case JAC_MINUTE: sync_time.minute=(uint8_t)n; break;
    case JAC_SECOND: sync_time.second=(uint8_t)n; break;
    case JAC_WEEKDAY: sync_time.weekday=(uint8_t)n; break;
    }
    sync_fields|=(uint8_t)(1u<<(field-JAC_YEAR));
}

static void settings_changed(void)
{
    if (save_state!=SAVE_REQUEST && save_state!=SAVE_WAIT && save_state!=SAVE_WRITING)
        save_state=SAVE_DIRTY;
    else draft_changed_during_save=true;
    dirty=true;
}
static bool parse_level(const char *value,uint8_t *level)
{
    uint16_t n=0;
    if (!value || !*value) return false;
    for (;*value;++value) {
        if (*value<'0' || *value>'9' || n>10u) return false;
        n=(uint16_t)(n*10u+(*value-'0'));
    }
    if (n>100) return false;
    *level=(uint8_t)n; return true;
}
static void settings_receive(uint16_t id,uint8_t field,const char *value)
{
    if (field==JAC_LEVEL) {
        uint8_t level;
        if (!parse_level(value,&level)) return;
        if ((id==ID_LED_LEVEL || id==ID_LED_NIGHT) && level) {
            if (id==ID_LED_LEVEL) draft.led_level=level;
            else draft.led_night_level=level;
            preview_level=level; preview_started=millis();
            led_preview=log_state==LOG_IDLE || log_state>=LOG_OK;
            settings_changed();
        }
        else if (id==ID_DAY_LEVEL || id==ID_NIGHT_LEVEL) {
            if (id==ID_DAY_LEVEL) draft.day_level=level; else draft.night_level=level;
            settings_changed();
#if JLOG_LIVE_DISPLAY
            display_preview=id==ID_DAY_LEVEL?PREVIEW_DAY:PREVIEW_NIGHT;
            queue_brightness(level);
#endif
        }
    } else if (field==JAC_STATE && (id==ID_AUTO || id==ID_12H) && value) {
        bool on=strcmp_P(value,JAC_ON)==0;
        if (!on && strcmp_P(value,JAC_OFF)!=0) return;
        if (id==ID_AUTO) { if (draft.automatic==on) return; select_auto(on); } else draft.twelve_hour=on;
        settings_changed();
    } else if (field==JAC_TEXT && (id==ID_DAY_TIME || id==ID_NIGHT_TIME)) {
        uint16_t minutes;
        bool ok=clock_parse_hhmm(value,&minutes);
        uint8_t bit=id==ID_DAY_TIME?1u:2u;
        if (ok) { if (id==ID_DAY_TIME) draft.day_start=minutes; else draft.night_start=minutes; }
        if (save_state==SAVE_WAIT) {
            save_seen|=bit;
            if (ok) {
                save_bad&=(uint8_t)~bit;
                if (id==ID_DAY_TIME) candidate.day_start=minutes; else candidate.night_start=minutes;
            } else save_bad|=bit;
        } else settings_changed();
    }
}

void jac_receive(uint8_t action,uint16_t id,uint8_t field,const char *value)
{
    if (action==JAC_DATETIME && sync_state==SYNC_WAIT && field!=JAC_END) {
        sync_field(field,value); return;
    }
    if (action==JAC_ACTION && ready && field!=JAC_END) {
        if (page==PAGE_SETTINGS) settings_receive(id,field,value);
        return;
    }
    if (field!=JAC_END) return;
    if (action==JAC_CONNECT || action==JAC_DISCONNECT) {
        cancel_display_preview();
        ready=paint_pending=false;
        if (upload_state==UPLOAD_ACTIVE) upload_finished(UPLOAD_INTERRUPTED);
        if (page==PAGE_CONFIRM) page=PAGE_LOG;
        test_pending=false;
        if (save_state==SAVE_REQUEST || save_state==SAVE_WAIT) { save_state=SAVE_TIMEOUT; dirty=true; }
        if (sync_state==SYNC_REQUEST || sync_state==SYNC_WAIT || sync_state==SYNC_QUEUED)
            sync_state=SYNC_CANCELLED;
        last_probe=millis()-1000UL;
    } else if (action==JAC_DATETIME && !ready) {
        paint_pending=true; /* Handshake alone never modifies RTC. */
    } else if (action==JAC_DATETIME && sync_state==SYNC_WAIT) {
        uint8_t frame[8];
        sync_state=millis()-sync_requested>=3000UL?SYNC_TIMEOUT:
            !sync_bad && sync_fields==127 && clock_encode(&sync_time,frame)?SYNC_QUEUED:SYNC_INVALID;
        dirty=true;
    } else if (action==JAC_ERROR && sync_state==SYNC_WAIT) {
        sync_state=SYNC_INVALID; dirty=true;
    } else if (action==JAC_ACTION && ready) {
        if (id>=ID_CLOCK && id<=ID_DIAG) {
            if (save_state==SAVE_REQUEST || save_state==SAVE_WAIT) return;
            if (page==(uint8_t)(id-ID_CLOCK)) return;
            if (id!=ID_CONFIG) cancel_display_preview();
            page=(uint8_t)(id-ID_CLOCK); paint_pending=true;
            if (page!=PAGE_LOG && upload_state==UPLOAD_ACTIVE) upload_finished(UPLOAD_INTERRUPTED);
        } else if (id==ID_RECORD_EVENT && (page==PAGE_CLOCK || page==PAGE_LOG)) {
            request_event();
        } else if (page==PAGE_LOG && id==ID_UPLOAD && !log_busy() && upload_state!=UPLOAD_ACTIVE) {
#if JLOG_EXTERNAL_EEPROM
            if (ext.state!=EXT_READY) return;
            upload_slot=ext.oldest; upload_remaining=EXT_CAPACITY;
#endif
            upload_state=UPLOAD_ACTIVE; upload_count=0; dirty=true;
        } else if (id==ID_CLEAR && page==PAGE_LOG && !log_busy() && upload_state!=UPLOAD_ACTIVE) {
            page=PAGE_CONFIRM; paint_pending=true;
        } else if (id==ID_CANCEL && page==PAGE_CONFIRM) {
            page=PAGE_LOG; paint_pending=true;
        } else if (id==ID_CONFIRM && page==PAGE_CONFIRM) {
            page=PAGE_LOG; paint_pending=true;
#if JLOG_EXTERNAL_EEPROM
            if (!log_busy() && ext.state==EXT_READY) {
                ext_clear(&ext); log_state=LOG_PURGE; dirty=true;
            }
#else
            if (!log_busy()) purge_begin(PURGE_ALL,0,false);
#endif
        } else if (id==ID_TEST && page==PAGE_DIAG) test_pending=true;
        else if (page==PAGE_SETTINGS && (id==ID_FORCE_DAY || id==ID_FORCE_NIGHT))
            select_mode(id==ID_FORCE_DAY?FORCE_DAY:FORCE_NIGHT);
        else if (id==ID_SAVE && page==PAGE_SETTINGS && save_state!=SAVE_REQUEST && save_state!=SAVE_WAIT && save_state!=SAVE_WRITING) {
            candidate=draft; draft_changed_during_save=false; save_state=SAVE_REQUEST; dirty=true;
        }
        else if (id==ID_SYNC && page==PAGE_CLOCK && (sync_state==SYNC_IDLE || sync_state>=SYNC_OK)) {
            sync_state=SYNC_REQUEST; dirty=true;
        }
    }
}

static void setup(void)
{
    uint8_t record[JCLOCK_SETTINGS_BYTES];
    clock_settings_default(&settings);
    eeprom_read_block(record,ee_settings,sizeof record);
    settings_active=clock_settings_decode(record,&settings);
    draft=settings; forced_mode=FORCE_AUTO; mode=255; display_preview=PREVIEW_NONE; upload_state=UPLOAD_IDLE;
#if JLOG_EXTERNAL_EEPROM
    ext_init(&ext);
#else
    log_count_records();
#endif
    jac_uart_init();
    display_spi_init();
    /* Active-low button (internal pull-up), active-high OC1A LED. */
    DDRD&=(uint8_t)~_BV(PD2); PORTD|=_BV(PD2);
    PORTB&=(uint8_t)~_BV(PB1); DDRB|=_BV(PB1);
    TCCR1A=_BV(WGM10); TCCR1B=_BV(WGM12)|_BV(CS11)|_BV(CS10);
    OCR1A=0; led_preview=false; log_state=led_pattern=LOG_IDLE;
#if !JLOG_EXTERNAL_EEPROM
    eeprom_read_block(purge_record,ee_storage.journal,4);
    if (purge_valid(purge_record)) {
        purge_append=false; purge_index=purge_byte=0; purge_verify=false; log_state=LOG_PURGE;
    }
#endif
    button_raw=button_stable=(PIND&_BV(PD2))==0; button_armed=false;
    button_changed=0;
    TCCR0A=_BV(WGM01); TCCR0B=0; TCNT0=0;
    OCR0A=TIMER0_COUNTS-1; TIFR0=_BV(OCF0A);
    TIMSK0=_BV(OCIE0A); TCCR0B=TIMER0_CLOCK;
    init_result=TWI_init(F_CPU,JCLOCK_I2C_HZ,bus_buffer,sizeof bus_buffer,20,bus_complete);
    sei();
    uint32_t now=millis();
    last_cycle=last_probe=now-1000UL;
    test_active=true; test_started=startup_started=now;
    startup_brightness_pending=true;
}

static void loop(void)
{
    jac_poll();
    uint32_t now=millis();
    button_service(now);
    log_feedback_service(now);
    mode_preview_service(now);
    TWI_poll(now);
    /* Avoid long console transmissions while an I2C deadline is active. */
    if (TWI_busy()) return;
    /* Finish short SPI frame before console output or another RTC cycle. */
    if (phase==BUS_DISPLAY || phase==BUS_BRIGHTNESS || sync_state==SYNC_ACTIVE) { bus_step(now); return; }
    if (ready && save_state==SAVE_REQUEST) {
        save_seen=save_bad=0; save_started=now; save_state=SAVE_WAIT;
        jac_getedit(ID_DAY_TIME); send();
        if (ready && save_state==SAVE_WAIT) { jac_getedit(ID_NIGHT_TIME); send(); }
    }
    save_service(now);
    log_service(now);
    if (test_pending) {
        test_pending=false; test_active=true; test_started=now; frame_valid=false;
        last_cycle=now-1000UL;
    }
    if (test_active && now-test_started>=3000UL) {
        test_active=false; last_cycle=now-1000UL;
    }
    startup_brightness_service(now);
    if (sync_state==SYNC_WAIT && now-sync_requested>=3000UL) {
        sync_state=SYNC_TIMEOUT; dirty=true;
    }
    if (ready && sync_state==SYNC_REQUEST) {
        sync_state=SYNC_WAIT; sync_fields=0; sync_bad=false;
        sync_requested=now; jac_datetime(); send();
    }
    if (paint_pending) {
        paint_pending=false; ready=true; paint();
    } else if (!ready && now-last_probe>=1000UL) {
        last_probe=now; jac_datetime(); send();
    } else if (ready && dirty) update();
    if (phase==BUS_IDLE && !paint_pending) upload_service();
    bus_step(millis());
}

int main(void)
{
    setup();
    for (;;) loop();
}
