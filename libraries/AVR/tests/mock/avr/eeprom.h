/* JAC - Paul Duke - MIT; host-only EEPROM simulation. */
#ifndef MOCK_EEPROM_H
#define MOCK_EEPROM_H
#include <stdint.h>
#include <string.h>
#define EEMEM
extern unsigned mock_eeprom_writes;
static inline int eeprom_is_ready(void) { return 1; }
static inline void eeprom_read_block(void *dest,const void *src,size_t size) { memcpy(dest,src,size); }
static inline void eeprom_update_byte(uint8_t *p,uint8_t v) { if (*p!=v) { *p=v; ++mock_eeprom_writes; } }
#endif
