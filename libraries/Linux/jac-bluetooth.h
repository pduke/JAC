/* JAC - JSON Automation Console | Paul Duke | SPDX-License-Identifier: MIT */
#ifndef JAC_BLUETOOTH_H
#define JAC_BLUETOOTH_H
/* Native Linux RFCOMM listener; explicit channel for initial testing. */
int jac_bluetooth_open(unsigned channel);
int jac_bluetooth_poll(void);
void jac_bluetooth_close(void);
#endif
