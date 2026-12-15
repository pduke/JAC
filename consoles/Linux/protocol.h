/*
 * JAC - JSON Automation Console
 *
 * File:        protocol.h
 * Description: Public interface and limits for JSON request parsing.
 *
 * Author:      Paul Duke
 * Created:     2026-11-30
 * Project:     https://github.com/pduke/JAC
 * License:     MIT
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef JAC_PROTOCOL_H
#define JAC_PROTOCOL_H
#include <cjson/cJSON.h>
#include <stdbool.h>
#define JAC_MAX_MESSAGE 65536
/* Returns an owned object, or NULL with a static, safe error description. */
cJSON *jac_parse_request(const char *line, const char **error);
const char *jac_field(const cJSON *object, const char *key);
/* Convert a flat string JSON object; encode=true produces compact wire JSON.
 * Caller releases returned text with cJSON_free(). */
char *jac_translate_json(const char *line, bool encode, const char **error);
#endif
