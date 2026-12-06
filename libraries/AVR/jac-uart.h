/* JAC - JSON Automation Console
 * File: jac-uart.h
 * Description: Optional native AVR USART0 transport.
 * Author: Paul Duke
 * Created: 2026-12-04
 * SPDX-License-Identifier: MIT
 */
#ifndef JAC_UART_H
#define JAC_UART_H
/* Call once at startup, before enabling global interrupts. */
void jac_uart_init(void);
#endif
