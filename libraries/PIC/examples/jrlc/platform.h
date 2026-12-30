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
typedef struct {
    uint32_t ticks, pre_us, pre_drain_us;
    uint16_t initial_high, initial_low, charged_adc, drained_adc;
    uint16_t pre_adc, pre_drain_adc;
} CapProbe;
/* 0=captured, -1=ADC/routing fault, -2=not discharged, -3=capture timeout, -4=precharge timeout. */
int probe_capacitance(uint8_t range,CapProbe *p);
uint32_t jrlc_cap_pf(uint32_t ticks,uint8_t range);
uint32_t jrlc_cap_correct(uint32_t pf,uint8_t range);
uint16_t jrlc_cap_code(uint32_t pf);
void platform_init(void);
uint32_t platform_ticks(void);
void probe_idle(void);
int probe_read(uint8_t range,uint8_t reverse,Probe *p,ProbeTrace *trace);
int probe_references(ProbeTrace *trace);
int jrlc_resistance(const Probe *p,uint8_t range,uint8_t reverse,uint32_t *ohms);
void jrlc_setup(void);
void jrlc_loop(void);
#endif
