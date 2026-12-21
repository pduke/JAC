/* JAC - Paul Duke - MIT; SparkFun legacy S7S hardware SPI transport. */
#ifndef JCLOCK_DISPLAY_SPI_H
#define JCLOCK_DISPLAY_SPI_H
#include <stdint.h>
#include "clock-core.h"
typedef enum { DISPLAY_BUSY, DISPLAY_SENT, DISPLAY_FAULT } DisplayResult;
void display_spi_init(void);
/* Frame remains owned by caller until poll reports completion. */
void display_spi_start(const uint8_t frame[JCLOCK_DISPLAY_BYTES], uint32_t now);
/* Two-byte EEPROM brightness command; frame[0]=0x7A, frame[1]=0..254. */
void display_spi_start_brightness(const uint8_t frame[2], uint32_t now);
DisplayResult display_spi_poll(uint32_t now);
#endif
