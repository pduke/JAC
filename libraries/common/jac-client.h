/* JAC - JSON Automation Console
 * File: jac-client.h
 * Description: Portable client core, streaming transmission and reception API.
 * Author: Paul Duke
 * Created: 2026-12-04
 * SPDX-License-Identifier: MIT
 */
#ifndef JAC_H
#define JAC_H
#include <stdint.h>
#include "jac-client-values.h"
#ifdef __cplusplus
extern "C" {
#endif
/* Platform supplies these. Write returns 0 on success, negative on failure;
 * read returns 0..255 or -1 when no byte is available. */
int jac_write(uint8_t ch);
int jac_read(void);
/* All command functions return 0 on success, -1 on misuse or transport error.
 * Only one command may be open; do not call concurrently or from interrupts. */
int jac_blank(void);
int jac_newline(void);
int jac_datetime(void);
int jac_addtext(uint16_t id, const char *text); /* id=0 omits ID */
int jac_settext(uint16_t id, const char *text);
int jac_addbutton(uint16_t id, const char *text);
int jac_weight(uint16_t weight);
int jac_valign(const char *alignment);
int jac_size(const char *size);
int jac_timezone(const char *zone);
int jac_addspace(void);
int jac_addline(void);
int jac_getconsole(void);
int jac_getswitch(uint16_t id);
int jac_getcheck(uint16_t id);
int jac_getbutton(uint16_t id);
int jac_getedit(uint16_t id);
int jac_addseek(uint16_t id);
int jac_getseek(uint16_t id);
int jac_getcolor(uint16_t id);
int jac_radiogroup(uint16_t id);
int jac_getradiogroup(uint16_t id);
int jac_addlist(uint16_t id);
int jac_getlist(uint16_t id);
int jac_getlisttext(uint16_t id);
int jac_listtimezones(uint16_t id);
int jac_addswitch(uint16_t id, const char * text);
int jac_addcheck(uint16_t id, const char * text);
int jac_setbutton(uint16_t id, const char * text);
int jac_addedit(uint16_t id, const char * text);
int jac_setedit(uint16_t id, const char * text);
int jac_addradiobutton(uint16_t id, const char * text);
int jac_addlistitem(uint16_t id, const char * text);
int jac_setswitch(uint16_t id, const char * value);
int jac_setcheck(uint16_t id, const char * value);
int jac_setseek(uint16_t id, int32_t level);
int jac_addcolor(uint16_t id);
int jac_setcolor(uint16_t id, const char * color);
int jac_addcolordisplay(uint16_t id);
int jac_setcolordisplay(uint16_t id, const char * color);
int jac_setradiogroup(uint16_t id, uint16_t selected);
int jac_setlist(uint16_t id, uint16_t index);
int jac_toast(const char * text);
/* Set the window title; finish with jac_send(). */
int jac_settitle(const char *title);
int jac_gravity(const char * v);
int jac_height(const char * v);
int jac_state(const char * v);
int jac_type(const char * v);
int jac_log(const char * v);
/* Append literal UTF-8 text to the console Application Log; finish with jac_send(). */
int jac_logwrite(const char *text);
int jac_live(const char * v);
int jac_setstyle(uint16_t id);
int jac_fgcolor(const char *v);
int jac_bgcolor(const char *v);
int jac_bordercolor(const char *v);
int jac_color(const char * v);
int jac_shape(const char * v);
int jac_orientation(const char * v);
int jac_length(uint16_t v);
int jac_rate(uint16_t v);
int jac_duration(uint16_t v);
int jac_min(int32_t v);
int jac_max(int32_t v);
int jac_level(int32_t v);
int jac_send(void);
/* Abort an unfinished line; deliberately invalidate it before the LF.
 * Retry if transport is still failing; after reconnect use jac_reset_tx(). */
int jac_abort(void);
void jac_reset_tx(void);
/* RX buffer includes the terminating NUL. Set consistently at library build time. */
#ifndef JAC_RX_SIZE
#define JAC_RX_SIZE 64
#endif
/* REP values, not control types: ACTION is routed by ID. */
enum { JAC_ACTION=1, JAC_DATETIME, JAC_GETCONSOLE, JAC_ERROR, JAC_CONNECT, JAC_DISCONNECT };
enum { JAC_END=0, JAC_STATE, JAC_TEXT, JAC_LEVEL, JAC_COLOR,
       JAC_SELECTED, JAC_INDEX, JAC_YEAR, JAC_MONTH, JAC_DAY,
       JAC_HOUR, JAC_MINUTE, JAC_SECOND, JAC_WEEKDAY,
       JAC_PLATFORM, JAC_VERSION, JAC_WIDTH, JAC_HEIGHT };
/* ACTION: one callback after validation; JAC_END/NULL for a button press.
 * CONNECT/DISCONNECT: one validated callback, ID zero, JAC_END/NULL.
 * Services: provisional fields followed by JAC_END/NULL on valid LF.
 * JAC_ERROR/JAC_END/NULL cancels provisional fields. Value is borrowed.
 * Callbacks must not reenter the receiver. */
void jac_receive(uint8_t action, uint16_t id, uint8_t field, const char *value);
void jac_poll(void);
void jac_reset_rx(void);
#ifdef __AVR__
/* Text pointers in program memory (PSTR). */
int jac_addtext_P(uint16_t id, const char *text);
int jac_settext_P(uint16_t id, const char *text);
int jac_addbutton_P(uint16_t id, const char *text);
int jac_valign_P(const char *alignment);
int jac_size_P(const char *size);
int jac_timezone_P(const char *zone);
int jac_addswitch_P(uint16_t id, const char * text);
int jac_addcheck_P(uint16_t id, const char * text);
int jac_setbutton_P(uint16_t id, const char * text);
int jac_addedit_P(uint16_t id, const char * text);
int jac_setedit_P(uint16_t id, const char * text);
int jac_addradiobutton_P(uint16_t id, const char * text);
int jac_addlistitem_P(uint16_t id, const char * text);
int jac_setswitch_P(uint16_t id, const char * value);
int jac_setcheck_P(uint16_t id, const char * value);
int jac_setcolor_P(uint16_t id, const char * color);
int jac_setcolordisplay_P(uint16_t id, const char * color);
int jac_toast_P(const char * text);
/* Set the window title; finish with jac_send(). */
int jac_settitle_P(const char *title);
int jac_gravity_P(const char * v);
int jac_height_P(const char * v);
int jac_state_P(const char * v);
int jac_type_P(const char * v);
int jac_log_P(const char * v);
int jac_logwrite_P(const char *text);
int jac_live_P(const char * v);
int jac_fgcolor_P(const char *v);
int jac_bgcolor_P(const char *v);
int jac_bordercolor_P(const char *v);
int jac_color_P(const char * v);
int jac_shape_P(const char * v);
int jac_orientation_P(const char * v);
#endif
#ifdef __cplusplus
}
#endif
#endif
