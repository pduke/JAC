/* JAC - Paul Duke - MIT. PIC18F27Q43 platform services. */
#ifndef JAC_PIC_PLATFORM_H
#define JAC_PIC_PLATFORM_H
#include <stdint.h>
#define F_CPU 64000000UL
#define PLATFORM_TICK_HZ 1000000UL
#define PLATFORM_NAME "PIC18F27Q43"
#define PLATFORM_MEMORY "Flash 128 KiB | SRAM 8 KiB | EEPROM 1 KiB"
#define PLATFORM_TIMER "Timer0 | 1 MHz | HFINTOSC"
#define PLATFORM_UPDATE "06"
#ifndef JAC_PIC_BAUD
#define JAC_PIC_BAUD 115200UL
#endif
void platform_init(void);
uint32_t platform_ticks(void);
void calculator_setup(void);
void calculator_loop(void);
#endif
