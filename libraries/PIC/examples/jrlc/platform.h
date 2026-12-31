/* JAC - Paul Duke - MIT. Two-terminal component tester prototype. */
#ifndef JRLC_PLATFORM_H
#define JRLC_PLATFORM_H
#include <stdint.h>
#define F_CPU 32000000UL
#define PLATFORM_TICK_HZ 1000000UL
#define JRLC_L_SMT_MHZ 32UL
#define JRLC_L_ZERO_TICKS 7UL /* measured short-circuit latency */
#define JRLC_L_MIN_TICKS 16UL /* provisional raw-count floor */
#define JRLC_L_MAX_TICKS (25000UL*JRLC_L_SMT_MHZ)
#define JRLC_L_DAC 22u
#define JRLC_L_DIAG_DAC 26u
#define JRLC_L_DIAG_RANGE 2u
#define JRLC_L_THRESHOLD (128UL*JRLC_L_DAC)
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
/* L diagnostic: 673 or 330.3-ohm sink, DAC 22/32 or diagnostic 26/32 threshold, one pulse. */
typedef struct {
    uint32_t ticks, drain_us;
    uint16_t initial_high, initial_low, source, sense, sink, final_high, final_low;
} IndProbe;
int probe_inductance(uint8_t range,IndProbe *p);
/* 1=valid estimate, 0=too few ticks or uncalibrated diagnostic, -1=invalid/range. */
int jrlc_inductance(const IndProbe *p,uint8_t range,uint32_t *uh,uint32_t *dcr_tenths);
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
