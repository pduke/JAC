/* JAC - Paul Duke - MIT. Two-terminal component tester prototype. */
#ifndef JRLC_PLATFORM_H
#define JRLC_PLATFORM_H
#include <stdint.h>
#define F_CPU 32000000UL
#define PLATFORM_TICK_HZ 1000000UL
#ifndef JAC_PIC_BAUD
#define JAC_PIC_BAUD 115200UL
#endif
typedef struct { uint16_t source, high, low; } Probe;
#define TRACE_COUNT 10u
typedef struct { uint16_t source[TRACE_COUNT], high[TRACE_COUNT], low[TRACE_COUNT]; } ProbeTrace;
void platform_init(void);
uint32_t platform_ticks(void);
void probe_idle(void);
int probe_read(uint8_t range,uint8_t reverse,Probe *p,ProbeTrace *trace);
int probe_references(ProbeTrace *trace);
int jrlc_resistance(const Probe *p,uint8_t range,uint8_t reverse,uint32_t *ohms);
void jrlc_setup(void);
void jrlc_loop(void);
#endif
