/* JAC - JSON Automation Console | Paul Duke | MIT | 2026-12-19
 * Bounded whole-entry retention for the diagnostic text buffer.
 * Counts GTK character positions (not UTF-8 bytes or visible wrapped rows).
 */
#ifndef JAC_DIAGNOSTIC_RETENTION_H
#define JAC_DIAGNOSTIC_RETENTION_H
#include <stddef.h>
#define JAC_LOG_MAX_ENTRIES 1000u
#define JAC_LOG_MAX_CHARS (1024u * 1024u)
typedef struct {
    size_t lengths[JAC_LOG_MAX_ENTRIES];
    size_t head, count, chars;
} JacLogRetention;

/* Reserve a new entry and return the number of characters (including
 * separators) to delete from the FRONT of the existing text buffer.
 * Store only complete entries. Caller must replace oversized messages
 * with a short placeholder BEFORE calling this function.
 */
static inline size_t jac_log_reserve(JacLogRetention *r, size_t length)
{
    size_t cut = 0;
    if (length > JAC_LOG_MAX_CHARS) return 0;
    while (r->count && (r->count >= JAC_LOG_MAX_ENTRIES ||
           r->chars + length + 1u > JAC_LOG_MAX_CHARS)) {
        size_t removed = r->lengths[r->head];
        r->head = (r->head + 1u) % JAC_LOG_MAX_ENTRIES;
        --r->count;
        if (r->count) ++removed; /* separator before the surviving entry */
        r->chars -= removed;
        cut += removed;
    }
    r->chars += length + (r->count ? 1u : 0u);
    r->lengths[(r->head + r->count) % JAC_LOG_MAX_ENTRIES] = length;
    ++r->count;
    return cut;
}
#endif
