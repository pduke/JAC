/* JAC - Paul Duke - MIT. NUCLEO-F303K8 platform services. */
#ifndef JAC_STM32_PLATFORM_H
#define JAC_STM32_PLATFORM_H
#include <stdint.h>
#ifndef F_CPU
#define F_CPU 64000000UL
#endif
#ifndef BAUD
#define BAUD 115200UL
#endif
#if F_CPU != 64000000UL
#error Initial F303K8 target requires the 64 MHz HSI PLL configuration
#endif
void platform_init(void);
uint32_t platform_ticks(void);
void calculator_setup(void);
void calculator_loop(void);
#endif
