/* JAC - Paul Duke - MIT. PIC platform services. */
#ifndef JAC_PIC_PLATFORM_H
#define JAC_PIC_PLATFORM_H
#include <stdint.h>
#if defined(JAC_PIC24)
#define F_CPU 32000000UL
#define PLATFORM_TICK_HZ 1000000UL
#define PLATFORM_NAME "PIC24FJ64GA002"
#define PLATFORM_MEMORY "Flash 64 KiB | SRAM 8 KiB"
#define PLATFORM_TIMER "Timer1 | 2 MHz | nominal FRCPLL"
#define PLATFORM_UPDATE "11"
#define PLATFORM_ARCH "PIC24"
#define PLATFORM_CPU_BITS "16-bit"
#define PLATFORM_UART "UART1"
#elif defined(JAC_PIC16)
#define F_CPU 32000000UL
#define PLATFORM_TICK_HZ 1000000UL
#define PLATFORM_NAME "PIC16F18446"
#define PLATFORM_MEMORY "Flash 16K words | SRAM 2 KiB | EEPROM 256 B"
#define PLATFORM_TIMER "Timer0 | 1 MHz | HFINTOSC"
#define PLATFORM_UPDATE "09"
#define PLATFORM_ARCH "PIC16"
#define PLATFORM_CPU_BITS "8-bit"
#define PLATFORM_UART "EUSART1"
#else
#define F_CPU 64000000UL
#define PLATFORM_TICK_HZ 1000000UL
#define PLATFORM_NAME "PIC18F27Q43"
#define PLATFORM_MEMORY "Flash 128 KiB | SRAM 8 KiB | EEPROM 1 KiB"
#define PLATFORM_TIMER "Timer0 | 1 MHz | HFINTOSC"
#define PLATFORM_UPDATE "06"
#define PLATFORM_ARCH "PIC18"
#define PLATFORM_CPU_BITS "8-bit"
#define PLATFORM_UART "UART1"
#endif
#ifndef JAC_PIC_BAUD
#define JAC_PIC_BAUD 115200UL
#endif
void platform_init(void);
uint32_t platform_ticks(void);
void calculator_setup(void);
void calculator_loop(void);
#endif
