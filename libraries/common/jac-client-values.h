/* JAC - JSON Automation Console
 * Author: Paul Duke
 * SPDX-License-Identifier: MIT
 */
#ifndef JAC_CLIENT_VALUES_H
#define JAC_CLIENT_VALUES_H
#include <string.h>
#ifdef __AVR__
#include <avr/pgmspace.h>
#define JAC_STRING_STORAGE
#else
#define JAC_STRING_STORAGE
#endif
#ifdef __cplusplus
extern "C" {
#endif
/* Shared protocol values. AVR callers must use the _P API. */
extern const char jac_value_DEFAULT[] JAC_STRING_STORAGE;
extern const char jac_value_LEFT[] JAC_STRING_STORAGE;
extern const char jac_value_CENTER[] JAC_STRING_STORAGE;
extern const char jac_value_RIGHT[] JAC_STRING_STORAGE;
extern const char jac_value_TOP[] JAC_STRING_STORAGE;
extern const char jac_value_BOTTOM[] JAC_STRING_STORAGE;
extern const char jac_value_FILL[] JAC_STRING_STORAGE;
extern const char jac_value_SMALL[] JAC_STRING_STORAGE;
extern const char jac_value_MEDIUM[] JAC_STRING_STORAGE;
extern const char jac_value_LARGE[] JAC_STRING_STORAGE;
extern const char jac_value_ON[] JAC_STRING_STORAGE;
extern const char jac_value_OFF[] JAC_STRING_STORAGE;
extern const char jac_value_YES[] JAC_STRING_STORAGE;
extern const char jac_value_NO[] JAC_STRING_STORAGE;
extern const char jac_value_TEXT_NORMAL[] JAC_STRING_STORAGE;
extern const char jac_value_TEXT_UPPER[] JAC_STRING_STORAGE;
extern const char jac_value_INTEGER[] JAC_STRING_STORAGE;
extern const char jac_value_SIGNED_INTEGER[] JAC_STRING_STORAGE;
extern const char jac_value_DECIMAL[] JAC_STRING_STORAGE;
extern const char jac_value_SIGNED_DECIMAL[] JAC_STRING_STORAGE;
extern const char jac_value_PASSWORD[] JAC_STRING_STORAGE;
extern const char jac_value_CIRCLE[] JAC_STRING_STORAGE;
extern const char jac_value_BOX[] JAC_STRING_STORAGE;
extern const char jac_value_HORIZONTAL[] JAC_STRING_STORAGE;
extern const char jac_value_VERTICAL[] JAC_STRING_STORAGE;
extern const char jac_value_APPLICATION[] JAC_STRING_STORAGE;
extern const char jac_value_DEVELOPMENT[] JAC_STRING_STORAGE;
extern const char jac_value_LINUX[] JAC_STRING_STORAGE;
extern const char jac_value_ANDROID[] JAC_STRING_STORAGE;
extern const char jac_value_WINDOWS[] JAC_STRING_STORAGE;
extern const char jac_value_MACOS[] JAC_STRING_STORAGE;
#ifdef __cplusplus
}
#endif
/* Arduino overrides this accessor to select its flash-string overloads. */
#define JAC_VALUE(name) jac_value_##name
#define JAC_DEFAULT JAC_VALUE(DEFAULT)
#define JAC_LEFT JAC_VALUE(LEFT)
#define JAC_CENTER JAC_VALUE(CENTER)
#define JAC_RIGHT JAC_VALUE(RIGHT)
#define JAC_TOP JAC_VALUE(TOP)
#define JAC_BOTTOM JAC_VALUE(BOTTOM)
#define JAC_FILL JAC_VALUE(FILL)
#define JAC_SMALL JAC_VALUE(SMALL)
#define JAC_MEDIUM JAC_VALUE(MEDIUM)
#define JAC_LARGE JAC_VALUE(LARGE)
#define JAC_ON JAC_VALUE(ON)
#define JAC_OFF JAC_VALUE(OFF)
#define JAC_YES JAC_VALUE(YES)
#define JAC_NO JAC_VALUE(NO)
#define JAC_TEXT_NORMAL JAC_VALUE(TEXT_NORMAL)
#define JAC_TEXT_UPPER JAC_VALUE(TEXT_UPPER)
#define JAC_INTEGER JAC_VALUE(INTEGER)
#define JAC_SIGNED_INTEGER JAC_VALUE(SIGNED_INTEGER)
#define JAC_DECIMAL JAC_VALUE(DECIMAL)
#define JAC_SIGNED_DECIMAL JAC_VALUE(SIGNED_DECIMAL)
#define JAC_PASSWORD JAC_VALUE(PASSWORD)
#define JAC_CIRCLE JAC_VALUE(CIRCLE)
#define JAC_BOX JAC_VALUE(BOX)
#define JAC_HORIZONTAL JAC_VALUE(HORIZONTAL)
#define JAC_VERTICAL JAC_VALUE(VERTICAL)
#define JAC_APPLICATION JAC_VALUE(APPLICATION)
#define JAC_DEVELOPMENT JAC_VALUE(DEVELOPMENT)
#define JAC_LINUX JAC_VALUE(LINUX)
#define JAC_ANDROID JAC_VALUE(ANDROID)
#define JAC_WINDOWS JAC_VALUE(WINDOWS)
#define JAC_MACOS JAC_VALUE(MACOS)
/* Compare a received RAM string with a shared protocol value. */
static inline int jac_value_is(const char *received, const char *expected) {
    if (!received || !expected) return 0;
#ifdef __AVR__
    return strcmp_P(received, expected) == 0;
#else
    return strcmp(received, expected) == 0;
#endif
}
#endif
