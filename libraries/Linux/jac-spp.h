/* JAC - JSON Automation Console | Paul Duke | SPDX-License-Identifier: MIT */
#ifndef JAC_SPP_H
#define JAC_SPP_H
/* Standard SPP server via the adjacent Linux-only BlueZ helper.
 * Incoming pairing is automatically accepted while running. */
int jac_spp_open(void);
int jac_spp_poll(void);
void jac_spp_close(void);
#endif
