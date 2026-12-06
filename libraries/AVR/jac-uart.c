/* JAC - JSON Automation Console
 * File: jac-uart.c
 * Description: Blocking USART0 TX and interrupt-driven RX transport.
 * Author: Paul Duke
 * Created: 2026-12-04
 * SPDX-License-Identifier: MIT
 */
#include "jac-uart.h"
#include "jac-client.h"
#include <avr/io.h>
#include <avr/interrupt.h>
#include <util/atomic.h>
#ifndef BAUD
#define BAUD 115200UL
#endif
#ifndef BAUD_TOL
#define BAUD_TOL 3
#endif
#include <util/setbaud.h>
#ifndef JAC_UART_RX_SIZE
#define JAC_UART_RX_SIZE 64
#endif
#if JAC_UART_RX_SIZE < 2 || JAC_UART_RX_SIZE > 256 || (JAC_UART_RX_SIZE & (JAC_UART_RX_SIZE-1))
#error JAC_UART_RX_SIZE must be a power of two from 2 to 256
#endif
#define NEXT(i) ((uint8_t)(((i)+1u) & (JAC_UART_RX_SIZE-1u)))
static volatile uint8_t ring[JAC_UART_RX_SIZE];
static volatile uint8_t head, tail, dropping, poison;
void jac_uart_init(void) {
    UCSR0B = 0;
    head = tail = dropping = poison = 0;
    UBRR0H = UBRRH_VALUE;
    UBRR0L = UBRRL_VALUE;
    UCSR0A = USE_2X ? _BV(U2X0) : 0;
    UCSR0C = _BV(UCSZ01) | _BV(UCSZ00);
    UCSR0B = _BV(RXEN0) | _BV(TXEN0) | _BV(RXCIE0);
}
ISR(USART_RX_vect) {
    uint8_t status = UCSR0A; /* Status must be read before UDR0. */
    uint8_t ch = UDR0;
    uint8_t next = NEXT(head);
    if (status & (_BV(FE0) | _BV(DOR0) | _BV(UPE0))) {
        tail = head; poison = 2; dropping = 1;
    } else if (dropping) {
        if (ch == '\n') dropping = 0;
    } else if (next == tail) {
        tail = head; poison = 2; dropping = ch != '\n';
    } else {
        ring[head] = ch; head = next;
    }
}
int jac_read(void) {
    int result = -1;
    ATOMIC_BLOCK(ATOMIC_RESTORESTATE) {
        /* Force the common parser to reject any partial message and emit
         * JAC_ERROR before receiving another line. No callback in the ISR. */
        if (poison) { result = poison == 2 ? 0 : '\n'; --poison; }
        else if (head != tail) { result = ring[tail]; tail = NEXT(tail); }
    }
    return result;
}
int jac_write(uint8_t ch) {
    while (!(UCSR0A & _BV(UDRE0))) { }
    UDR0 = ch;
    return 0;
}
