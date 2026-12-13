/* JAC - JSON Automation Console | Paul Duke | MIT */
#ifndef JAC_SERIAL_SESSION_H
#define JAC_SERIAL_SESSION_H
#include <stdbool.h>
#include <stdint.h>
/* Transport-independent startup handshake. Time is monotonic milliseconds.
 * An acknowledged session stays ready until its transport is closed. */
typedef struct { bool active; int64_t last; } JacSerialSession;
static inline void jac_serial_session_stop(JacSerialSession *s) { s->active=false; }
static inline void jac_serial_session_start(JacSerialSession *s,int64_t now) {
    *s=(JacSerialSession){.active=true,.last=now};
}
static inline bool jac_serial_session_retry(JacSerialSession *s,int64_t now) {
    if(!s->active || now-s->last<1000)return false;
    s->last=now;return true;
}
#endif
