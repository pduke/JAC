/* JAC - Paul Duke - MIT. PIC16 RC timing prototype. */
#ifndef JRLC_PLATFORM_H
#define JRLC_PLATFORM_H
#include <stdint.h>
#define F_CPU 32000000UL
#define PLATFORM_TICK_HZ 1000000UL
#ifndef JAC_PIC_BAUD
#define JAC_PIC_BAUD 115200UL
#endif
void platform_init(void);
uint32_t platform_ticks(void);
void rc_stop(void);
void rc_precharge(void);
void rc_start(void);
int rc_capture(uint32_t *ticks); /* 0 pending, 1 capture, -1 timer limit */
int rc_adc(void); /* -1 timeout; otherwise 12-bit capacitor voltage */
void jrlc_setup(void);
void jrlc_loop(void);
uint32_t jrlc_ohms(uint32_t ticks);
uint32_t jrlc_bin_ohms(uint32_t ohms);
#endif
