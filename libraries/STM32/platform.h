/* JAC - Paul Duke - MIT. STM32 platform services. */
#ifndef JAC_STM32_PLATFORM_H
#define JAC_STM32_PLATFORM_H
#include <stdint.h>
#ifdef JAC_STM32_F446RE
#define PLATFORM_CPU_HZ 180000000UL
#define PLATFORM_TICK_HZ 90000000UL
#define PLATFORM_NAME "STM32F446RE"
#define PLATFORM_MEMORY "Flash 512 KiB | SRAM 128 KiB"
#define PLATFORM_TIMER "TIM2 | 90 MHz | HSI + PLL"
#define PLATFORM_UPDATE "03"
#else
#define PLATFORM_CPU_HZ 64000000UL
#define PLATFORM_TICK_HZ 64000000UL
#define PLATFORM_NAME "STM32F303K8"
#define PLATFORM_MEMORY "Flash 64 KiB | SRAM 12+4 KiB"
#define PLATFORM_TIMER "TIM2 | CPU clock | HSI + PLL"
#define PLATFORM_UPDATE "01"
#endif
#ifndef F_CPU
#define F_CPU PLATFORM_CPU_HZ
#endif
#ifndef BAUD
#define BAUD 115200UL
#endif
#if F_CPU != PLATFORM_CPU_HZ
#error CPU clock must match selected STM32 board configuration
#endif
void platform_init(void);
uint32_t platform_ticks(void);
void calculator_setup(void);
void calculator_loop(void);
#endif
