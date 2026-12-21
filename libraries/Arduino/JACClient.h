/* JAC - JSON Automation Console
 * Arduino Stream adapter. Author: Paul Duke
 * SPDX-License-Identifier: MIT
 */
#ifndef JAC_ARDUINO_H
#define JAC_ARDUINO_H
#include <Arduino.h>
#include "jac-client-keywords.h"
#include "jac-client.h"
#ifdef __AVR__
/* Select the flash overload without copying the shared string. */
#undef JAC_VALUE
#define JAC_VALUE(name) reinterpret_cast<const __FlashStringHelper *>(jac_value_##name)
inline int jac_value_is(const char *received, const __FlashStringHelper *expected) {
    return jac_value_is(received, reinterpret_cast<const char *>(expected));
}
#endif
/* One active stream. Caller configures serial speed before calling. */
void jac_begin(Stream &stream);
void jac_end();
/* Arduino flash strings: use AVR program memory or normal memory on
 * architectures where F() refers to memory-mapped flash. */
#ifdef __AVR__
#define JAC_FLASH_ID(name) inline int name(uint16_t id, const __FlashStringHelper *s) { return name##_P(id, reinterpret_cast<const char *>(s)); }
#define JAC_FLASH(name) inline int name(const __FlashStringHelper *s) { return name##_P(reinterpret_cast<const char *>(s)); }
#else
#define JAC_FLASH_ID(name) inline int name(uint16_t id, const __FlashStringHelper *s) { return name(id, reinterpret_cast<const char *>(s)); }
#define JAC_FLASH(name) inline int name(const __FlashStringHelper *s) { return name(reinterpret_cast<const char *>(s)); }
#endif
JAC_FLASH_ID(jac_addtext)
JAC_FLASH_ID(jac_settext)
JAC_FLASH_ID(jac_addbutton)
JAC_FLASH_ID(jac_addswitch)
JAC_FLASH_ID(jac_addcheck)
JAC_FLASH_ID(jac_setbutton)
JAC_FLASH_ID(jac_addedit)
JAC_FLASH_ID(jac_setedit)
JAC_FLASH_ID(jac_addradiobutton)
JAC_FLASH_ID(jac_addlistitem)
JAC_FLASH_ID(jac_setswitch)
JAC_FLASH_ID(jac_setcheck)
JAC_FLASH_ID(jac_setcolor)
JAC_FLASH_ID(jac_setcolordisplay)
JAC_FLASH(jac_valign)
JAC_FLASH(jac_size)
JAC_FLASH(jac_timezone)
JAC_FLASH(jac_toast)
JAC_FLASH(jac_settitle)
JAC_FLASH(jac_gravity)
JAC_FLASH(jac_height)
JAC_FLASH(jac_state)
JAC_FLASH(jac_type)
JAC_FLASH(jac_log)
JAC_FLASH(jac_logwrite)
JAC_FLASH(jac_live)
JAC_FLASH(jac_fgcolor)
JAC_FLASH(jac_bgcolor)
JAC_FLASH(jac_bordercolor)
JAC_FLASH(jac_color)
JAC_FLASH(jac_shape)
JAC_FLASH(jac_orientation)
#undef JAC_FLASH
#undef JAC_FLASH_ID
#endif
