/* JAC - 24LC256 circular event logger. SPDX-License-Identifier: MIT */
#ifndef JLOG_EXTERNAL_LOG_H
#define JLOG_EXTERNAL_LOG_H
#include "TWI.h"
#include <stdint.h>
#include <stdbool.h>
#define EXT_ADDRESS 0x50u
#define EXT_PAGE 64u
#define EXT_CAPACITY 4088u
#define EXT_BUFFER 66u
enum { EXT_HEADER, EXT_MARK, EXT_MARK_CHECK, EXT_ERASE, EXT_ERASE_CHECK,
       EXT_FORMAT, EXT_FORMAT_CHECK, EXT_SCAN, EXT_READY, EXT_APPEND_READ,
       EXT_APPEND, EXT_APPEND_CHECK, EXT_FETCH, EXT_FETCHED, EXT_ERROR };
typedef struct {
    uint32_t stamp, written_at;
    uint16_t count, next, oldest, sequence, oldest_seq, cursor;
    uint16_t used_end, erase_end; /* exclusive slot boundary, page aligned */
    uint8_t state;
    bool waiting, occupied, valid;
} ExtLog;
void ext_init(ExtLog *e);
void ext_clear(ExtLog *e);
void ext_append(ExtLog *e, uint32_t stamp);
void ext_fetch(ExtLog *e, uint16_t slot);
bool ext_step(ExtLog *e, uint8_t *buffer, uint32_t now);
void ext_complete(ExtLog *e, uint8_t *buffer, TWI_result result, uint16_t count, uint32_t now);
uint16_t ext_next(uint16_t slot);
#endif
