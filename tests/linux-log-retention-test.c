/* JAC - JSON Automation Console | Paul Duke | MIT | 2026-12-19 */
#include "../consoles/Linux/diagnostic-retention.h"
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

static unsigned checks;
#define CHECK(c) do { assert(c); ++checks; } while (0)

/* Independent simple shift-array reference, no circular indexing. */
typedef struct { size_t count, chars, lengths[JAC_LOG_MAX_ENTRIES]; } Reference;
static void exercise(JacLogRetention *r, Reference *ref, size_t length)
{
    size_t cut=0, previous=ref->chars;
    while (ref->count) {
        size_t total=length;
        for (size_t i=0; i<ref->count; ++i) total += ref->lengths[i]+1;
        if (ref->count<JAC_LOG_MAX_ENTRIES && total<=JAC_LOG_MAX_CHARS) break;
        cut += ref->lengths[0] + (ref->count>1?1u:0u);
        --ref->count;
        memmove(ref->lengths,ref->lengths+1,ref->count*sizeof(size_t));
    }
    ref->lengths[ref->count++]=length;
    ref->chars=ref->count-1;
    for (size_t i=0;i<ref->count;++i) ref->chars += ref->lengths[i];
    CHECK(jac_log_reserve(r,length)==cut);
    CHECK(r->count==ref->count);
    CHECK(r->chars==ref->chars);
    CHECK(r->chars==previous-cut+length+(r->count>1?1u:0u));
    CHECK(r->count<=JAC_LOG_MAX_ENTRIES && r->chars<=JAC_LOG_MAX_CHARS);
    for (size_t i=0;i<r->count;++i)
        CHECK(r->lengths[(r->head+i)%JAC_LOG_MAX_ENTRIES]==ref->lengths[i]);
}
int main(void)
{
    JacLogRetention r={0}; Reference ref={0};
    /* Full frames, escaped maximum-size error, separator, exact capacity. */
    exercise(&r,&ref,65536+100);
    exercise(&r,&ref,4u*65536+100);
    exercise(&r,&ref,1024*1024);
    exercise(&r,&ref,1);
    exercise(&r,&ref,50);
    /* Exercise wrapping and count-based eviction. */
    for (size_t i=0;i<2500;++i) exercise(&r,&ref,25+i%90);
    CHECK(r.count==JAC_LOG_MAX_ENTRIES);
    /* Mixed sizes including entries below/above the old 2048 limit. */
    uint32_t seed=1234567;
    for (size_t i=0;i<10000;++i) {
        seed=seed*1664525u+1013904223u;
        exercise(&r,&ref,(seed%7==0)?1u+(seed%524288u):20u+(seed%3000u));
    }
    /* Clear resets all counters; an oversized caller entry is not reserved. */
    r=(JacLogRetention){0}; ref=(Reference){0};
    CHECK(jac_log_reserve(&r,JAC_LOG_MAX_CHARS+1u)==0 && r.count==0);
    exercise(&r,&ref,42);
    CHECK(r.count==1 && r.chars==42);
    printf("Linux log retention: %u checks passed.\n",checks);
    return 0;
}
