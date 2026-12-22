/* JAC - Paul Duke - MIT. Standalone Bluetooth setup, no console needed. */
#ifndef BT_CONFIG_H
#define BT_CONFIG_H
#include <stdbool.h>
#include <stdint.h>
#define BT_NAME "PIC27Q43"
#define BT_BAUD 115200UL
#define BT_RESPONSE_SIZE 80
typedef enum { BT_SEARCH, BT_CONFIGURE, BT_SUCCESS, BT_FAILURE } BtStatus;
/* Implemented by the target or host test. Exchange returns false on
 * receive error or overflow; an empty result means no reply. */
void bt_set_baud(uint32_t baud);
bool bt_exchange(const char *command, char response[BT_RESPONSE_SIZE]);
void bt_status(BtStatus status);
bool bt_configure(void);
#endif
