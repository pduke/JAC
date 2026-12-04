/* JAC - JSON Automation Console
 * Arduino transport adapter. Author: Paul Duke
 * SPDX-License-Identifier: MIT
 */
#include "JACClient.h"
static Stream *port;
void jac_begin(Stream &stream) {
    port = &stream;
    jac_reset_tx();
    jac_reset_rx();
}
void jac_end() {
    port = nullptr;
    jac_reset_tx();
    jac_reset_rx();
}
extern "C" int jac_write(uint8_t ch) {
    return port && port->write(ch) == 1 ? 0 : -1;
}
extern "C" int jac_read(void) {
    return port && port->available() > 0 ? port->read() : -1;
}
