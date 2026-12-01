/*
 * JAC - JSON Automation Console
 *
 * File:        protocol.c
 * Description: JSON request parsing, validation, and field extraction.
 *
 * Author:      Paul Duke
 * Created:     2026-11-30
 * Project:     https://github.com/pduke/JAC
 * License:     MIT
 *
 * SPDX-License-Identifier: MIT
 */

#include "protocol.h"
#include <string.h>
#include <ctype.h>

const char *jac_field(const cJSON *object, const char *key)
{
    return cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(object, key));
}
/* The wire format is deliberately restricted to flat string objects.
 * Validate the lexical shape before cJSON decodes the strings. */
static void space(const char **p)
{
    while (**p == ' ' || **p == '\t' || **p == '\r') ++*p;
}
static int string_token(const char **p)
{
    if (**p != '"') return 0;
    ++*p;
    while (**p && **p != '"') {
        unsigned char c = (unsigned char)*(*p)++;
        if (c < 32) return 0;
        if (c == '\\') {
            c = (unsigned char)**p;
            if (!c) return 0;
            ++*p;
            if (c == 'u') {
                int zero = 1;
                for (int i = 0; i < 4; ++i) {
                    unsigned char h = (unsigned char)**p;
                    if (!isxdigit(h)) return 0;
                    if (h != '0') zero = 0;
                    ++*p;
                }
                if (zero) return 0; /* C strings cannot represent embedded NUL. */
            } else if (!strchr("\"\\/bfnrt", c)) return 0;
        }
    }
    if (**p != '"') return 0;
    ++*p;
    return 1;
}
static int flat_object(const char *p)
{
    space(&p);
    if (*p++ != '{') return 0;
    space(&p);
    if (*p != '}') for (;;) {
        if (!string_token(&p)) return 0;
        space(&p);
        if (*p++ != ':') return 0;
        space(&p);
        if (!string_token(&p)) return 0;
        space(&p);
        if (*p != ',') break;
        ++p; space(&p);
    }
    if (*p++ != '}') return 0;
    space(&p);
    return *p == '\0';
}
cJSON *jac_parse_request(const char *line, const char **error)
{
    *error = "INVALIDJSON: expected a flat JSON object containing string values";
    if (!line) return NULL;
    if (strlen(line) > JAC_MAX_MESSAGE) { *error = "INVALIDJSON: message too long"; return NULL; }
    if (!flat_object(line)) return NULL;
    cJSON *obj = cJSON_ParseWithOpts(line, NULL, 1);
    if (!obj) return NULL;
    for (cJSON *a = obj->child; a; a = a->next) {
        if (!*a->string) { *error = "INVALIDPARAM: empty field name"; goto fail; }
        for (const char *s = a->string; *s; ++s) {
            if (*s < 'A' || *s > 'Z') { *error = "INVALIDPARAM: field names must be uppercase"; goto fail; }
        }
        for (cJSON *b = a->next; b; b = b->next) {
            if (strcmp(a->string, b->string) == 0) { *error = "INVALIDPARAM: duplicate field"; goto fail; }
        }
    }
    if (!jac_field(obj, "REQ") || jac_field(obj, "REP")) {
        *error = "INVALIDPARAM: expected REQ and no REP"; goto fail;
    }
    *error = NULL;
    return obj;
fail:
    cJSON_Delete(obj);
    return NULL;
}
