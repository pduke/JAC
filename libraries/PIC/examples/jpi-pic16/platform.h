/* JAC - Paul Duke - MIT. Standalone PIC16 pi benchmark. */
#ifndef JPI_PIC16_PLATFORM_H
#define JPI_PIC16_PLATFORM_H
#include <stdint.h>
#define F_CPU 32000000UL
#define PLATFORM_TICK_HZ 1000000UL
#ifndef JAC_PIC_BAUD
#define JAC_PIC_BAUD 115200UL
#endif
void platform_init(void);
uint32_t platform_ticks(void);
void jpi_setup(void);
void jpi_loop(void);
#endif
