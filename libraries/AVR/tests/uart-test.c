/* JAC - JSON Automation Console
 * File: uart-test.c
 * Description: Host simulation of UART receive and parser recovery.
 * Author: Paul Duke
 * Created: 2026-12-04
 * SPDX-License-Identifier: MIT
 */
#include <avr/io.h>
#include <assert.h>
#include <stdio.h>
#include "jac-uart.h"
#include "jac-client.h"
volatile uint8_t UCSR0A,UCSR0B,UCSR0C,UBRR0H,UBRR0L,UDR0;
void USART_RX_vect(void);
static unsigned errors, actions;
void jac_receive(uint8_t action,uint16_t id,uint8_t field,const char *value) {
    (void)value;
    if (action==JAC_ERROR) ++errors;
    else { assert(action==JAC_ACTION && id==2 && field==JAC_END); ++actions; }
}
static void rx(uint8_t ch,uint8_t status) { UCSR0A=status; UDR0=ch; USART_RX_vect(); }
static void feed(const char *s) { while (*s) rx((uint8_t)*s++,0); }
int main(void) {
    jac_uart_init();
    assert(UBRR0L==16 && UCSR0A==_BV(U2X0));
    assert(jac_read()==-1);
    for (unsigned i=0;i<63;i++) rx((uint8_t)i,0);
    for (unsigned i=0;i<63;i++) assert(jac_read()==(int)i);
    assert(jac_read()==-1);
    rx(255,0); assert(jac_read()==255);
    UCSR0A=_BV(UDRE0); assert(jac_write(123)==0 && UDR0==123);
    feed("{\"REP\":\"ACTION\",\"ID\":\"2\"}\n"); jac_poll(); assert(actions==1);
    feed("{\"REP\":\"ACTION\","); jac_poll();
    for (unsigned i=0;i<64;i++) rx('x',0);
    feed("\"ID\":\"2\"}\n");
    feed("{\"REP\":\"ACTION\",\"ID\":\"2\"}\n"); jac_poll();
    assert(errors==1 && actions==2);
    feed("{\"REP\":\"ACTION\",\"ID\":\"2\"}"); jac_poll();
    rx('\n',_BV(FE0)); feed("discard\n");
    feed("{\"REP\":\"ACTION\",\"ID\":\"2\"}\n"); jac_poll();
    assert(errors==2 && actions==3);
    for (unsigned i=0;i<63;i++) rx('x',0);
    rx('\n',0); feed("{\"REP\":\"ACTION\",\"ID\":\"2\"}\n"); jac_poll();
    assert(errors==3 && actions==4);
    puts("Native UART host simulation passed");
}
