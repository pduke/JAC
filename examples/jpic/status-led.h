/* JAC - Paul Duke - MIT. Nonblocking programmer status indicator. */
#ifndef JPIC_STATUS_LED_H
#define JPIC_STATUS_LED_H
#include <stdbool.h>
#include <stdint.h>
typedef enum { LED_IDLE, LED_BUSY, LED_SUCCESS, LED_ERROR } led_mode;
typedef struct { led_mode mode; uint64_t since_ms; bool activity; } led_status;
typedef struct { bool blue, red; uint16_t green; } led_output; /* active brightness 0..256 */
void led_status_set(led_status *status, led_mode mode, uint64_t now);
/* Toggle busy green brightness only; returns active PWM level (0 or 128). */
uint16_t led_status_progress(led_status *status);
led_output led_status_sample(led_status *status, uint64_t now);
#endif
