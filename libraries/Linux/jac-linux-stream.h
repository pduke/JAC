/* JAC - JSON Automation Console
 * File: jac-linux-stream.h | Description: Internal Linux stream adapter interface
 * Author: Paul Duke | Created: 2026-12-10
 * SPDX-License-Identifier: MIT
 */
#ifndef JAC_LINUX_STREAM_H
#define JAC_LINUX_STREAM_H
int jac_serial_validate(const char *path, unsigned baud, unsigned bits, char parity, unsigned stop, char flow);
void jac_linux_stream_nonblocking(int enabled);
int jac_linux_stream_busy(void);
int jac_linux_stream_flush(void);
int jac_linux_stream_adopt_socket(int socket_fd);
#endif
