/* JAC - JSON Automation Console
 * File: jac-client-tx.c
 * Description: Allocation-free streaming JSON request writer.
 * Author: Paul Duke
 * Created: 2026-12-04
 * SPDX-License-Identifier: MIT
 */
#include "jac-client.h"
#include "jac-client-strings.h"
#include "jac-client-keywords.h"
#ifdef __AVR__
#include <avr/pgmspace.h>
#define L(s) PSTR(s)
static uint8_t next(const char *p, uint8_t flash) { return flash ? pgm_read_byte(p) : (uint8_t)*p; }
#else
#define L(s) (s)
static uint8_t next(const char *p, uint8_t flash) { (void)flash; return (uint8_t)*p; }
#endif
/* 0 idle, 1 open, 2 failed. One byte of persistent TX state. */
static uint8_t state;
static int put(uint8_t c) {
    if (jac_write(c) != 0) { state=2; return -1; }
    return 0;
}
static int raw(const char *p, uint8_t flash) {
    uint8_t c;
    while ((c=next(p++,flash)) != 0) if (put(c)) return -1;
    return 0;
}
static int literal(const char *p) { return raw(p,1); }
static uint8_t hex(uint8_t n) { return (uint8_t)(n<10 ? '0'+n : 'A'+n-10); }
static int quoted(const char *p, uint8_t flash) {
    uint8_t c;
    if (put('"')) return -1;
    while ((c=next(p++,flash)) != 0) {
        if (c=='"' || c=='\\') { if (put('\\') || put(c)) return -1; }
        else if (c<32) { if (literal(L("\\u00")) || put(hex(c>>4)) || put(hex(c&15))) return -1; }
        else if (put(c)) return -1;
    }
    return put('"');
}
static int begin(const char *cmd) {
    if (state) return -1;
    state=1;
    if (literal(L("{\"" JAC_WIRE_WORD(REQ) "\":\"")) || literal(cmd) || put('"')) return -1;
    return 0;
}
static int key(const char *name) {
    if (state!=1) return -1;
    if (literal(L(",\"")) || literal(name) || literal(L("\":"))) return -1;
    return 0;
}
static int field(const char *name, const char *value, uint8_t flash) {
    if (!value || key(name)) return -1;
    return quoted(value,flash);
}
static int number(const char *name, uint16_t n) {
    char digits[5]; uint8_t used=0;
    if (key(name) || put('"')) return -1;
    do { digits[used++]=(char)('0'+n%10); n/=10; } while(n);
    while (used) if (put((uint8_t)digits[--used])) return -1;
    return put('"');
}
static int signed_number(const char *name, int32_t value) {
    char digits[10]; uint8_t used=0; uint32_t n;
    if (value == INT32_MIN || key(name) || put('"')) return -1;
    if (value < 0) { if (put('-')) return -1; n=(uint32_t)(-value); }
    else n=(uint32_t)value;
    do { digits[used++]=(char)('0'+n%10); n/=10; } while(n);
    while (used) if (put((uint8_t)digits[--used])) return -1;
    return put('"');
}
static int textcmd(const char *cmd, uint16_t id, const char *text, uint8_t flash, uint8_t required) {
    if ((required && !id) || !text || begin(cmd)) return -1;
    if (id && number(jac_wire_ID,id)) return -1;
    return field(jac_wire_TEXT,text,flash);
}
int jac_blank(void) { return begin(jac_wire_BLANK); }
int jac_newline(void) { return begin(jac_wire_NEWLINE); }
int jac_datetime(void) { return begin(jac_wire_DATETIME); }
int jac_addtext(uint16_t id,const char *text) { return textcmd(jac_wire_ADDTEXT,id,text,0,0); }
int jac_settext(uint16_t id,const char *text) { return textcmd(jac_wire_SETTEXT,id,text,0,1); }
int jac_addbutton(uint16_t id,const char *text) { return textcmd(jac_wire_ADDBUTTON,id,text,0,1); }
int jac_weight(uint16_t weight) { return number(jac_wire_WEIGHT,weight); }
int jac_valign(const char *v) { return field(jac_wire_VALIGN,v,0); }
int jac_size(const char *v) { return field(jac_wire_SIZE,v,0); }
int jac_timezone(const char *v) { return field(jac_wire_TIMEZONE,v,0); }
#ifdef __AVR__
int jac_addtext_P(uint16_t id,const char *text) { return textcmd(jac_wire_ADDTEXT,id,text,1,0); }
int jac_settext_P(uint16_t id,const char *text) { return textcmd(jac_wire_SETTEXT,id,text,1,1); }
int jac_addbutton_P(uint16_t id,const char *text) { return textcmd(jac_wire_ADDBUTTON,id,text,1,1); }
int jac_valign_P(const char *v) { return field(jac_wire_VALIGN,v,1); }
int jac_size_P(const char *v) { return field(jac_wire_SIZE,v,1); }
int jac_timezone_P(const char *v) { return field(jac_wire_TIMEZONE,v,1); }
#endif
int jac_addspace(void) { if (begin(jac_wire_ADDSPACE)) return -1; return 0; }
int jac_addline(void) { if (begin(jac_wire_ADDLINE)) return -1; return 0; }
int jac_getconsole(void) { if (begin(jac_wire_GETCONSOLE)) return -1; return 0; }
int jac_getswitch(uint16_t id) { if (!id || begin(jac_wire_GETSWITCH)) return -1; if (number(jac_wire_ID,id)) return -1; return 0; }
int jac_getcheck(uint16_t id) { if (!id || begin(jac_wire_GETCHECK)) return -1; if (number(jac_wire_ID,id)) return -1; return 0; }
int jac_getbutton(uint16_t id) { if (!id || begin(jac_wire_GETBUTTON)) return -1; if (number(jac_wire_ID,id)) return -1; return 0; }
int jac_getedit(uint16_t id) { if (!id || begin(jac_wire_GETEDIT)) return -1; if (number(jac_wire_ID,id)) return -1; return 0; }
int jac_addseek(uint16_t id) { if (!id || begin(jac_wire_ADDSEEK)) return -1; if (number(jac_wire_ID,id)) return -1; return 0; }
int jac_getseek(uint16_t id) { if (!id || begin(jac_wire_GETSEEK)) return -1; if (number(jac_wire_ID,id)) return -1; return 0; }
int jac_getcolor(uint16_t id) { if (!id || begin(jac_wire_GETCOLOR)) return -1; if (number(jac_wire_ID,id)) return -1; return 0; }
int jac_radiogroup(uint16_t id) { if (!id || begin(jac_wire_RADIOGROUP)) return -1; if (number(jac_wire_ID,id)) return -1; return 0; }
int jac_getradiogroup(uint16_t id) { if (!id || begin(jac_wire_GETRADIOGROUP)) return -1; if (number(jac_wire_ID,id)) return -1; return 0; }
int jac_addlist(uint16_t id) { if (!id || begin(jac_wire_ADDLIST)) return -1; if (number(jac_wire_ID,id)) return -1; return 0; }
int jac_getlist(uint16_t id) { if (!id || begin(jac_wire_GETLIST)) return -1; if (number(jac_wire_ID,id)) return -1; return 0; }
int jac_getlisttext(uint16_t id) { if (!id || begin(jac_wire_GETLISTTEXT)) return -1; if (number(jac_wire_ID,id)) return -1; return 0; }
int jac_listtimezones(uint16_t id) { if (!id || begin(jac_wire_LISTTIMEZONES)) return -1; if (number(jac_wire_ID,id)) return -1; return 0; }
int jac_addswitch(uint16_t id, const char * text) { if (!id || !text || begin(jac_wire_ADDSWITCH)) return -1; if (number(jac_wire_ID,id)) return -1; if (field(jac_wire_TEXT,text,0)) return -1; return 0; }
int jac_addcheck(uint16_t id, const char * text) { if (!id || !text || begin(jac_wire_ADDCHECK)) return -1; if (number(jac_wire_ID,id)) return -1; if (field(jac_wire_TEXT,text,0)) return -1; return 0; }
int jac_setbutton(uint16_t id, const char * text) { if (!id || !text || begin(jac_wire_SETBUTTON)) return -1; if (number(jac_wire_ID,id)) return -1; if (field(jac_wire_TEXT,text,0)) return -1; return 0; }
int jac_addedit(uint16_t id, const char * text) { if (!id || !text || begin(jac_wire_ADDEDIT)) return -1; if (number(jac_wire_ID,id)) return -1; if (field(jac_wire_TEXT,text,0)) return -1; return 0; }
int jac_setedit(uint16_t id, const char * text) { if (!id || !text || begin(jac_wire_SETEDIT)) return -1; if (number(jac_wire_ID,id)) return -1; if (field(jac_wire_TEXT,text,0)) return -1; return 0; }
int jac_addradiobutton(uint16_t id, const char * text) { if (!id || !text || begin(jac_wire_ADDRADIOBUTTON)) return -1; if (number(jac_wire_ID,id)) return -1; if (field(jac_wire_TEXT,text,0)) return -1; return 0; }
int jac_addlistitem(uint16_t id, const char * text) { if (!id || !text || begin(jac_wire_ADDLISTITEM)) return -1; if (number(jac_wire_ID,id)) return -1; if (field(jac_wire_TEXT,text,0)) return -1; return 0; }
int jac_setswitch(uint16_t id, const char * value) { if (!id || !value || begin(jac_wire_SETSWITCH)) return -1; if (number(jac_wire_ID,id)) return -1; if (field(jac_wire_STATE,value,0)) return -1; return 0; }
int jac_setcheck(uint16_t id, const char * value) { if (!id || !value || begin(jac_wire_SETCHECK)) return -1; if (number(jac_wire_ID,id)) return -1; if (field(jac_wire_STATE,value,0)) return -1; return 0; }
int jac_setseek(uint16_t id, int32_t level) { if (!id || level == INT32_MIN || begin(jac_wire_SETSEEK)) return -1; if (number(jac_wire_ID,id)) return -1; if (signed_number(jac_wire_LEVEL,level)) return -1; return 0; }
int jac_addcolor(uint16_t id) { if (!id || begin(jac_wire_ADDCOLOR)) return -1; if (number(jac_wire_ID,id)) return -1; return 0; }
int jac_setcolor(uint16_t id, const char * color) { if (!id || !color || begin(jac_wire_SETCOLOR)) return -1; if (number(jac_wire_ID,id)) return -1; if (field(jac_wire_COLOR,color,0)) return -1; return 0; }
int jac_addcolordisplay(uint16_t id) { if (begin(jac_wire_ADDCOLORDISPLAY)) return -1; if ((id && number(jac_wire_ID,id))) return -1; return 0; }
int jac_setcolordisplay(uint16_t id, const char * color) { if (!id || !color || begin(jac_wire_SETCOLORDISPLAY)) return -1; if (number(jac_wire_ID,id)) return -1; if (field(jac_wire_COLOR,color,0)) return -1; return 0; }
int jac_setradiogroup(uint16_t id, uint16_t selected) { if (!id || begin(jac_wire_SETRADIOGROUP)) return -1; if (number(jac_wire_ID,id)) return -1; if ((selected ? number(jac_wire_SELECTED,selected) : field(jac_wire_SELECTED,L(""),1))) return -1; return 0; }
int jac_setlist(uint16_t id, uint16_t index) { if (!id || begin(jac_wire_SETLIST)) return -1; if (number(jac_wire_ID,id)) return -1; if (number(jac_wire_INDEX,index)) return -1; return 0; }
int jac_logwrite(const char *text) { return textcmd(jac_wire_LOGWRITE,0,text,0,0); }
int jac_toast(const char * text) { if (!text || begin(jac_wire_TOAST)) return -1; if (field(jac_wire_TEXT,text,0)) return -1; return 0; }
int jac_settitle(const char *title) { if (!title || begin(jac_wire_SETTITLE)) return -1; return field(jac_wire_TITLE,title,0); }
int jac_gravity(const char * v) { return field(jac_wire_GRAVITY,v,0); }
int jac_height(const char * v) { return field(jac_wire_HEIGHT,v,0); }
int jac_state(const char * v) { return field(jac_wire_STATE,v,0); }
int jac_type(const char * v) { return field(jac_wire_TYPE,v,0); }
int jac_log(const char * v) { return field(jac_wire_LOG,v,0); }
int jac_live(const char * v) { return field(jac_wire_LIVE,v,0); }
int jac_setstyle(uint16_t id) { if (!id || begin(jac_wire_SETSTYLE)) return -1; return number(jac_wire_ID,id); }
int jac_fgcolor(const char *v) { return field(jac_wire_FGCOLOR,v,0); }
int jac_bgcolor(const char *v) { return field(jac_wire_BGCOLOR,v,0); }
int jac_bordercolor(const char *v) { return field(jac_wire_BORDERCOLOR,v,0); }
int jac_color(const char * v) { return field(jac_wire_COLOR,v,0); }
int jac_shape(const char * v) { return field(jac_wire_SHAPE,v,0); }
int jac_orientation(const char * v) { return field(jac_wire_ORIENTATION,v,0); }
int jac_length(uint16_t v) { return number(jac_wire_LENGTH,v); }
int jac_rate(uint16_t v) { return number(jac_wire_RATE,v); }
int jac_duration(uint16_t v) { return number(jac_wire_DURATION,v); }
int jac_min(int32_t v) { return signed_number(jac_wire_MIN,v); }
int jac_max(int32_t v) { return signed_number(jac_wire_MAX,v); }
int jac_level(int32_t v) { return signed_number(jac_wire_LEVEL,v); }
#ifdef __AVR__
int jac_addswitch_P(uint16_t id, const char * text) { if (!id || !text || begin(jac_wire_ADDSWITCH)) return -1; if (number(jac_wire_ID,id)) return -1; if (field(jac_wire_TEXT,text,1)) return -1; return 0; }
int jac_addcheck_P(uint16_t id, const char * text) { if (!id || !text || begin(jac_wire_ADDCHECK)) return -1; if (number(jac_wire_ID,id)) return -1; if (field(jac_wire_TEXT,text,1)) return -1; return 0; }
int jac_setbutton_P(uint16_t id, const char * text) { if (!id || !text || begin(jac_wire_SETBUTTON)) return -1; if (number(jac_wire_ID,id)) return -1; if (field(jac_wire_TEXT,text,1)) return -1; return 0; }
int jac_addedit_P(uint16_t id, const char * text) { if (!id || !text || begin(jac_wire_ADDEDIT)) return -1; if (number(jac_wire_ID,id)) return -1; if (field(jac_wire_TEXT,text,1)) return -1; return 0; }
int jac_setedit_P(uint16_t id, const char * text) { if (!id || !text || begin(jac_wire_SETEDIT)) return -1; if (number(jac_wire_ID,id)) return -1; if (field(jac_wire_TEXT,text,1)) return -1; return 0; }
int jac_addradiobutton_P(uint16_t id, const char * text) { if (!id || !text || begin(jac_wire_ADDRADIOBUTTON)) return -1; if (number(jac_wire_ID,id)) return -1; if (field(jac_wire_TEXT,text,1)) return -1; return 0; }
int jac_addlistitem_P(uint16_t id, const char * text) { if (!id || !text || begin(jac_wire_ADDLISTITEM)) return -1; if (number(jac_wire_ID,id)) return -1; if (field(jac_wire_TEXT,text,1)) return -1; return 0; }
int jac_setswitch_P(uint16_t id, const char * value) { if (!id || !value || begin(jac_wire_SETSWITCH)) return -1; if (number(jac_wire_ID,id)) return -1; if (field(jac_wire_STATE,value,1)) return -1; return 0; }
int jac_setcheck_P(uint16_t id, const char * value) { if (!id || !value || begin(jac_wire_SETCHECK)) return -1; if (number(jac_wire_ID,id)) return -1; if (field(jac_wire_STATE,value,1)) return -1; return 0; }
int jac_setcolor_P(uint16_t id, const char * color) { if (!id || !color || begin(jac_wire_SETCOLOR)) return -1; if (number(jac_wire_ID,id)) return -1; if (field(jac_wire_COLOR,color,1)) return -1; return 0; }
int jac_setcolordisplay_P(uint16_t id, const char * color) { if (!id || !color || begin(jac_wire_SETCOLORDISPLAY)) return -1; if (number(jac_wire_ID,id)) return -1; if (field(jac_wire_COLOR,color,1)) return -1; return 0; }
int jac_logwrite_P(const char *text) { return textcmd(jac_wire_LOGWRITE,0,text,1,0); }
int jac_toast_P(const char * text) { if (!text || begin(jac_wire_TOAST)) return -1; if (field(jac_wire_TEXT,text,1)) return -1; return 0; }
int jac_settitle_P(const char *title) { if (!title || begin(jac_wire_SETTITLE)) return -1; return field(jac_wire_TITLE,title,1); }
int jac_gravity_P(const char * v) { return field(jac_wire_GRAVITY,v,1); }
int jac_height_P(const char * v) { return field(jac_wire_HEIGHT,v,1); }
int jac_state_P(const char * v) { return field(jac_wire_STATE,v,1); }
int jac_type_P(const char * v) { return field(jac_wire_TYPE,v,1); }
int jac_log_P(const char * v) { return field(jac_wire_LOG,v,1); }
int jac_live_P(const char * v) { return field(jac_wire_LIVE,v,1); }
int jac_fgcolor_P(const char *v) { return field(jac_wire_FGCOLOR,v,1); }
int jac_bgcolor_P(const char *v) { return field(jac_wire_BGCOLOR,v,1); }
int jac_bordercolor_P(const char *v) { return field(jac_wire_BORDERCOLOR,v,1); }
int jac_color_P(const char * v) { return field(jac_wire_COLOR,v,1); }
int jac_shape_P(const char * v) { return field(jac_wire_SHAPE,v,1); }
int jac_orientation_P(const char * v) { return field(jac_wire_ORIENTATION,v,1); }
#endif
int jac_send(void) {
    if (state!=1) return -1;
    if (put('}') || put('\n')) return -1;
    state=0; return 0;
}
int jac_abort(void) {
    if (!state) return 0;
    /* Protocol 0.15 explicitly rejects embedded NUL through the next LF. */
    if (put(0) || put('\n')) return -1;
    state=0; return 0;
}
void jac_reset_tx(void) { state=0; }
