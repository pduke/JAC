#ifndef JAC_PROTOCOL_H
#define JAC_PROTOCOL_H
#include <cjson/cJSON.h>
#define JAC_MAX_MESSAGE 8192
/* Returns an owned object, or NULL with a static, safe error description. */
cJSON *jac_parse_request(const char *line, const char **error);
const char *jac_field(const cJSON *object, const char *key);
#endif
