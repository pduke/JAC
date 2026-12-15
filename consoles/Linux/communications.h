/* JAC - JSON Automation Console
 * File: communications.h
 * Author: Paul Duke | Created: 2026-12-02
 * SPDX-License-Identifier: MIT
 */
#ifndef JAC_COMMUNICATIONS_H
#define JAC_COMMUNICATIONS_H
#include <stdbool.h>
#define JAC_WIRE_LIMIT 65536u
typedef struct JacCommunications JacCommunications;
typedef void (*JacCommCallback)(void *, const char *);
JacCommunications *jac_comm_new(JacCommCallback line, JacCommCallback error, void *data);
void jac_comm_free(JacCommunications *c);
bool jac_comm_open(JacCommunications *c, const char *path, unsigned baud, unsigned bits, const char *parity, unsigned stop, const char *flow);
/* Adopt an already connected TCP socket; takes ownership even on failure. */
bool jac_comm_adopt_tcp(JacCommunications *c, int fd);
bool jac_comm_adopt_bluetooth(JacCommunications *c, int fd);
void jac_comm_close(JacCommunications *c);
bool jac_comm_connected(const JacCommunications *c);
bool jac_comm_send(JacCommunications *c, const char *line);
/* On serial, terminate any partial reply left in the remote parser first. */
bool jac_comm_send_connect(JacCommunications *c);
bool jac_comm_send_connect_line(JacCommunications *c, const char *line);
/* Do not accumulate retry notifications behind a blocked transport. */
bool jac_comm_output_pending(const JacCommunications *c);
/* Activity pulses reflect successful OS byte transfers, not queued messages. */
bool jac_comm_tx_active(const JacCommunications *c);
bool jac_comm_rx_active(const JacCommunications *c);
/* Poll without blocking; false means the device is closed. */
bool jac_comm_poll(JacCommunications *c);
/* Best-effort bounded output drain for orderly disconnect; no RX callbacks. */
bool jac_comm_flush(JacCommunications *c, unsigned timeout_ms);
const char *jac_comm_error(const JacCommunications *c);
#endif
