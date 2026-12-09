/* JAC - JSON Automation Console
 * File: jac-serial.h
 * Description: POSIX serial transport for the common JAC client.
 * Author: Paul Duke | Created: 2026-12-08
 * SPDX-License-Identifier: MIT
 */
#ifndef JAC_SERIAL_H
#define JAC_SERIAL_H
/* One connection, single-threaded. Returns 0 on success, -1 with errno on failure.
 * bits: 7 or 8; parity: N/E/O; stop: 1 or 2; flow: N/S/H (none/software/hardware).
 */
int jac_serial_open(const char *path, unsigned baud, unsigned bits, char parity,
                    unsigned stop, char flow);
void jac_serial_close(void);
/* Sticky errno from a transport failure; zero while healthy. */
int jac_serial_error(void);
#endif
