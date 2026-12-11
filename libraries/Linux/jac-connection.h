/* JAC - JSON Automation Console
 * File: jac-connection.h | Description: Cooperative Linux transport recovery
 * Author: Paul Duke | Created: 2026-12-10
 * SPDX-License-Identifier: MIT
 */
#ifndef JAC_CONNECTION_H
#define JAC_CONNECTION_H
/* Single connection; serial path must remain valid until close.
 * Start configures recovery; serial may initially be absent. TCP bind errors
 * are returned to caller. Poll returns 1 when a new stream opens, 0 otherwise.
 * Call regularly from the application loop. No retry sleeps. */
int jac_connection_serial(const char *path, unsigned baud, unsigned bits,
                          char parity, unsigned stop, char flow);
int jac_connection_tcp(unsigned port);
int jac_connection_bluetooth(unsigned channel);
/* Standard SPP with automatic pairing while running. */
int jac_connection_spp(void);
void jac_connection_retry(unsigned milliseconds);
int jac_connection_poll(void);
int jac_connection_connected(void);
void jac_connection_close(void);
#endif
