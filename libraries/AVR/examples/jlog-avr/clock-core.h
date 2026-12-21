/*
 * JAC - JSON Automation Console
 * File: clock-core.h
 * Description: Portable DS3232 calendar decoding and S7S display formatting.
 * Author: Paul Duke
 * Created: 2026-12-20
 * SPDX-License-Identifier: MIT
 */
#ifndef JCLOCK_CORE_H
#define JCLOCK_CORE_H
#include <stdint.h>
#include <stdbool.h>
#define JCLOCK_RTC_ADDRESS 0x68
#define JCLOCK_RTC_BYTES 16
#define JCLOCK_DISPLAY_BYTES 7
#define JCLOCK_SETTINGS_BYTES 10
#define JCLOCK_SETTINGS_MAGIC 0xA5u
#define JCLOCK_LOG_BYTES 5
#define JCLOCK_LOG_CAPACITY 202
#define JCLOCK_LED_DEFAULT 20u
#define JCLOCK_LED_NIGHT_DEFAULT 2u
typedef struct {
    uint16_t day_start, night_start; /* minutes since midnight */
    uint8_t day_level, night_level, led_level, led_night_level;
    bool automatic, twelve_hour;
} ClockSettings;
typedef enum { CLOCK_DAY, CLOCK_NIGHT, CLOCK_FALLBACK, CLOCK_FIXED } ClockMode;
void clock_settings_default(ClockSettings *s);
bool clock_settings_encode(const ClockSettings *s, uint8_t record[JCLOCK_SETTINGS_BYTES]);
bool clock_settings_decode(const uint8_t record[JCLOCK_SETTINGS_BYTES], ClockSettings *s);
bool clock_parse_hhmm(const char *text, uint16_t *minutes);
void clock_format_hhmm(uint16_t minutes, char text[6]);

typedef struct {
    uint16_t year;
    uint8_t month, day, hour, minute, second, weekday;
} ClockTime;

/* DS3232 registers 0..0x0F, read in one burst.
 * Calendar validity and oscillator stop flag are independent.
 * Epoch convention: century bit 0 = 2000..2099, 1 = 2100..2199.
 */
bool clock_decode(const uint8_t raw[JCLOCK_RTC_BYTES], ClockTime *time);
/* Encode a validated 2000..2099 local calendar as register pointer + 7 BCD bytes. */
bool clock_encode(const ClockTime *time, uint8_t frame[8]);
/* True for the requested calendar or up to two seconds later, including rollover. */
bool clock_matches(const ClockTime *requested, const ClockTime *actual);
void clock_format(const ClockTime *time, char text[20]);
/* Local calendar seconds since 2000-01-01; supported range 2000..2099. */
bool clock_timestamp(const ClockTime *time, uint32_t *stamp);
void clock_log_encode(uint32_t stamp, uint8_t record[JCLOCK_LOG_BYTES]);
bool clock_log_decode(const uint8_t record[JCLOCK_LOG_BYTES], uint32_t *stamp);
/* Noon-to-noon group; -1 denotes the morning of 2000-01-01. */
int32_t clock_log_day(uint32_t stamp);
bool clock_from_timestamp(uint32_t stamp, ClockTime *time);
ClockMode clock_mode(const ClockSettings *s, const ClockTime *t, bool valid);
/* S7S cursor reset, four ASCII characters, punctuation mask. */
void clock_display_frame(const ClockTime *time, bool valid, bool test, bool twelve_hour,
                         uint8_t frame[JCLOCK_DISPLAY_BYTES]);
#endif
