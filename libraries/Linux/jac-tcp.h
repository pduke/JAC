/* JAC - JSON Automation Console
 * File: jac-tcp.h | Description: TCP transport for the Linux client
 * Author: Paul Duke | Created: 2026-12-10
 * SPDX-License-Identifier: MIT
 */
#ifndef JAC_TCP_H
#define JAC_TCP_H
/* Listen on IPv4 interfaces and wait for one connection. Returns 0 or -1
 * with errno. Listener closes after accept. No automatic recovery yet. */
int jac_tcp_open(unsigned port);
void jac_tcp_close(void);
int jac_tcp_error(void);
#endif
