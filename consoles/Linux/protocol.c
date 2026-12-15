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
#include "../../libraries/common/jac-client-keywords.h"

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
static cJSON *parse_flat(const char *line, const char **error)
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
    *error = NULL;
    return obj;
fail:
    cJSON_Delete(obj);
    return NULL;
}

cJSON *jac_parse_request(const char *line, const char **error)
{
    cJSON *obj = parse_flat(line, error);
    if (obj && (!jac_field(obj, "REQ") || jac_field(obj, "REP"))) {
        *error = "INVALIDPARAM: expected REQ and no REP";
        cJSON_Delete(obj);
        return NULL;
    }
    return obj;
}

/* All substitutions occur here, at the console boundary. Never scan or
 * replace substrings in user text, titles, numbers, RGB or time zones. */
static const struct { const char *word, *code; } dictionary[] = {
#define ENTRY(name) { #name, JAC_CODE_##name },
    JAC_KEYWORD_LIST(ENTRY)
#undef ENTRY
};
static const char *translate(const char *word, bool encode)
{
    for (size_t i = 0; i < sizeof dictionary / sizeof dictionary[0]; ++i)
        if (!strcmp(word, encode ? dictionary[i].word : dictionary[i].code))
            return encode ? dictionary[i].code : dictionary[i].word;
    return NULL;
}
static bool enum_field(const char *key)
{
    static const char *const fields[] = { "REQ", "REP", "SIZE", "GRAVITY",
        "VALIGN", "MODE", "STATE", "TYPE", "LOG", "LIVE", "SHAPE", "ORIENTATION" };
    for (size_t i = 0; i < sizeof fields / sizeof fields[0]; ++i)
        if (!strcmp(key, fields[i])) return true;
    return false;
}
static bool style_field(const char *key)
{
    return !strcmp(key, "FGCOLOR") || !strcmp(key, "BGCOLOR") || !strcmp(key, "BORDERCOLOR");
}
char *jac_translate_json(const char *line, bool encode, const char **error)
{
    cJSON *input = parse_flat(line, error);
    if (!input) return NULL;
    cJSON *output = cJSON_CreateObject();
    char *result = NULL;
    *error = "INVALIDPARAM: invalid compact protocol keyword or value";
    if (!output) goto done;
    for (const cJSON *item = input->child; item; item = item->next) {
        const char *key = encode ? item->string : translate(item->string, false);
        if (!key) goto done;
        const char *outkey = encode ? translate(key, true) : key;
        if (!outkey) goto done;
        const char *val = item->valuestring;
        if (enum_field(key)) {
            val = translate(val, encode);
            if (!val) goto done;
        } else if (!strcmp(key, "HEIGHT")) {
            /* Named spacer/divider heights, or unchanged numeric heights. */
            const char *candidate = translate(val, encode);
            const char *full = encode ? val : candidate;
            if (full && (!strcmp(full,"SMALL") || !strcmp(full,"MEDIUM") || !strcmp(full,"LARGE")))
                val = candidate;
        } else if (style_field(key)) {
            if (!strcmp(val, encode ? "DEFAULT" : JAC_CODE_DEFAULT))
                val = encode ? JAC_CODE_DEFAULT : "DEFAULT";
        } else if (!strcmp(key, "PLATFORM")) {
            /* Known platform identifiers; leave future identifiers alone. */
            const char *candidate = translate(val, encode);
            const char *full = encode ? val : candidate;
            if (full && (!strcmp(full,"LINUX") || !strcmp(full,"ANDROID") ||
                         !strcmp(full,"WINDOWS") || !strcmp(full,"MACOS"))) val = candidate;
        }
        if (cJSON_GetObjectItemCaseSensitive(output, outkey) ||
            !cJSON_AddStringToObject(output, outkey, val)) goto done;
    }
    result = cJSON_PrintUnformatted(output);
    if (result && strlen(result) > JAC_MAX_MESSAGE) {
        cJSON_free(result); result = NULL;
        *error = "INVALIDJSON: translated message too long";
    } else if (result) *error = NULL;
done:
    cJSON_Delete(output);
    cJSON_Delete(input);
    return result;
}
