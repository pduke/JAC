/* JAC - JSON Automation Console
 * File: jac-tcp.h | Description: TCP transport for the Linux client
 * Author: Paul Duke | Created: 2026-12-10
 * SPDX-License-Identifier: MIT
 */
#ifndef JAC_TCP_H
#define JAC_TCP_H
/* Open a persistent nonblocking IPv4 listener. Returns 0 or -1 with errno. */
int jac_tcp_open(unsigned port);
/* Accept if idle: 1 new connection, 0 no connection, -1 error. */
int jac_tcp_poll(void);
void jac_tcp_close(void);
int jac_tcp_error(void);
#endif
