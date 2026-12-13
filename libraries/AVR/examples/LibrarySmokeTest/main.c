/* JAC - JSON Automation Console
 * File: main.c
 * Description: Native AVR library smoke test.
 * Author: Paul Duke
 * Created: 2026-12-04
 * SPDX-License-Identifier: MIT
 */
#include "jac-client.h"
#include "jac-uart.h"
#include <avr/io.h>
#include <avr/interrupt.h>
#include <avr/pgmspace.h>
#include <util/atomic.h>
#include <stdbool.h>
#include <string.h>
static bool ready, paintPending, resetPending, enabled;
static uint32_t lastProbe, lastUpdate;
/* Timer0 belongs to this demo, not to the JAC library. */
#if F_CPU % 64000UL == 0 && F_CPU / 64000UL >= 1 && F_CPU / 64000UL <= 256
#define TIMER0_COUNTS (F_CPU / 64000UL)
#define TIMER0_CLOCK (_BV(CS01) | _BV(CS00))
#elif F_CPU % 256000UL == 0 && F_CPU / 256000UL >= 1 && F_CPU / 256000UL <= 256
#define TIMER0_COUNTS (F_CPU / 256000UL)
#define TIMER0_CLOCK _BV(CS02)
#else
#error Demo requires an exact 1 ms Timer0 tick with prescaler 64 or 256
#endif
static volatile uint32_t ticks;
ISR(TIMER0_COMPA_vect) { ++ticks; }
static uint32_t millis(void) {
    uint32_t result;
    ATOMIC_BLOCK(ATOMIC_RESTORESTATE) { result = ticks; }
    return result;
}
static void send_and_poll(void) { jac_send(); jac_poll(); }
static uint32_t count;
static void paint(void) {
    jac_blank(); send_and_poll();

    // Center the heading across the available width.
    jac_addtext_P(0, PSTR("JAC library smoke test"));
    jac_size_P(JAC_LARGE); jac_weight(1); jac_gravity_P(JAC_CENTER); send_and_poll();
    jac_newline(); send_and_poll();
    jac_addline(); send_and_poll();
    jac_addspace(); jac_height_P(JAC_SMALL); send_and_poll();

    // Center the counter label and its larger numeric display.
    jac_addtext_P(0, PSTR("Counter"));
    jac_weight(1); jac_gravity_P(JAC_CENTER); send_and_poll();
    jac_newline(); send_and_poll();
    jac_addtext_P(1, PSTR("0"));
    jac_size_P(JAC_LARGE); jac_weight(1); jac_gravity_P(JAC_CENTER); send_and_poll();
    jac_newline(); send_and_poll();
    jac_addspace(); jac_height_P(JAC_MEDIUM); send_and_poll();
    jac_addline(); send_and_poll();
    jac_addspace(); jac_height_P(JAC_SMALL); send_and_poll();

    // Flexible outer and middle spaces keep the controls balanced.
    jac_addspace(); jac_weight(1); send_and_poll();
    jac_addbutton_P(2, PSTR("Reset counter")); send_and_poll();
    jac_addspace(); jac_weight(1); send_and_poll();
    jac_addswitch_P(3, PSTR("Board LED"));
    jac_state_P(enabled ? JAC_ON : JAC_OFF); send_and_poll();
    jac_addspace(); jac_weight(1); send_and_poll();
    jac_newline(); send_and_poll();
}
static void update(void) {
    char digits[11];
    char *p = digits + sizeof digits;
    uint32_t n = count;
    *--p = 0;
    do { *--p = (char)('0' + n % 10); n /= 10; } while (n);
    jac_settext(1, p); jac_send();
}
void jac_receive(uint8_t action, uint16_t id, uint8_t field, const char *value) {
    if (action == JAC_CONNECT && field == JAC_END) {
        ready = paintPending = false;
        lastProbe = millis() - 1000UL;
    } else if (action == JAC_DISCONNECT && field == JAC_END) {
        ready = paintPending = false;
    } else if (action == JAC_DATETIME && field == JAC_END) {
        if (!ready) paintPending = true;
    } else if (action == JAC_ACTION && ready) {
        if (id == 2 && field == JAC_END) resetPending = true;
        if (id == 3 && field == JAC_STATE && value) {
            if (jac_value_is(value,JAC_ON)) enabled = true;
            else if (jac_value_is(value,JAC_OFF)) enabled = false;
            else return;
            if (enabled) PORTB |= _BV(PB5);
            else PORTB &= (uint8_t)~_BV(PB5);
        }
    }
}
static void setup(void) {
    DDRB |= _BV(PB5);
    PORTB &= (uint8_t)~_BV(PB5);
    jac_uart_init();
    TCCR0A = _BV(WGM01);
    TCCR0B = 0;
    TCNT0 = 0;
    OCR0A = TIMER0_COUNTS - 1;
    TIFR0 = _BV(OCF0A);
    TIMSK0 = _BV(OCIE0A);
    TCCR0B = TIMER0_CLOCK;
    sei();
    lastProbe = millis() - 1000UL;
}
static void loop(void) {
    jac_poll();
    uint32_t now = millis();
    if (paintPending) {
        paintPending = false; ready = true; paint(); lastUpdate = now;
    }
    if (!ready && now - lastProbe >= 1000UL) {
        lastProbe = now; jac_datetime(); jac_send();
    }
    if (ready && resetPending) {
        resetPending = false; count = 0; update(); lastUpdate = now;
    }
    if (ready && now - lastUpdate >= 1000UL) {
        lastUpdate = now; ++count; update();
    }
}

int main(void) {
    setup();
    for (;;) loop();
}
