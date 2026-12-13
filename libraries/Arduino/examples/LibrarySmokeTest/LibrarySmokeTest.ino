/* JAC - JSON Automation Console
 * Library-based serial smoke test. Author: Paul Duke
 * SPDX-License-Identifier: MIT
 */
#include <JACClient.h>
#include <stdlib.h>
#include <string.h>
static bool ready, paintPending, resetPending, enabled;
static unsigned long lastProbe, lastUpdate;
static uint32_t count;
static void paint() {
    jac_blank(); jac_send();

    // Center the heading across the available width.
    jac_addtext(0, F("JAC library smoke test"));
    jac_size(JAC_LARGE); jac_weight(1); jac_gravity(JAC_CENTER); jac_send();
    jac_newline(); jac_send();
    jac_addline(); jac_send();
    jac_addspace(); jac_height(JAC_SMALL); jac_send();

    // Center the counter label and its larger numeric display.
    jac_addtext(0, F("Counter"));
    jac_weight(1); jac_gravity(JAC_CENTER); jac_send();
    jac_newline(); jac_send();
    jac_addtext(1, F("0"));
    jac_size(JAC_LARGE); jac_weight(1); jac_gravity(JAC_CENTER); jac_send();
    jac_newline(); jac_send();
    jac_addspace(); jac_height(JAC_MEDIUM); jac_send();
    jac_addline(); jac_send();
    jac_addspace(); jac_height(JAC_SMALL); jac_send();

    // Flexible outer and middle spaces keep the controls balanced.
    jac_addspace(); jac_weight(1); jac_send();
    jac_addbutton(2, F("Reset counter")); jac_send();
    jac_addspace(); jac_weight(1); jac_send();
    jac_addswitch(3, F("Board LED"));
    jac_state(enabled ? JAC_ON : JAC_OFF); jac_send();
    jac_addspace(); jac_weight(1); jac_send();
    jac_newline(); jac_send();
}
static void update() {
    char digits[11];
    char *p = digits + sizeof digits;
    uint32_t n = count;
    *--p = 0;
    do { *--p = char('0' + n % 10); n /= 10; } while (n);
    jac_settext(1, p); jac_send();
}
void jac_receive(uint8_t action, uint16_t id, uint8_t field, const char *value) {
    if (action == JAC_CONNECT && field == JAC_END) {
        ready = paintPending = false;
        lastProbe = millis() - 1000UL;
    } else if (action == JAC_DISCONNECT && field == JAC_END) {
        ready = paintPending = false;
    } else if (action == JAC_DATETIME && field == JAC_END) {
        if (!ready) paintPending = true;
    } else if (action == JAC_ACTION && ready) {
        if (id == 2 && field == JAC_END) resetPending = true;
        if (id == 3 && field == JAC_STATE && value) {
            if (jac_value_is(value,JAC_ON)) enabled = true;
            else if (jac_value_is(value,JAC_OFF)) enabled = false;
            else return;
            digitalWrite(LED_BUILTIN, enabled ? HIGH : LOW);
        }
    }
}
void setup() {
    pinMode(LED_BUILTIN, OUTPUT);
    digitalWrite(LED_BUILTIN, LOW);
    Serial.begin(115200);
    jac_begin(Serial);
    lastProbe = millis() - 1000UL;
}
void loop() {
    if (!Serial) {
        ready = paintPending = resetPending = false;
        jac_reset_rx(); jac_reset_tx();
        return;
    }
    jac_poll();
    unsigned long now = millis();
    if (paintPending) {
        paintPending = false; ready = true; paint(); lastUpdate = now;
    }
    if (!ready && now - lastProbe >= 1000UL) {
        lastProbe = now; jac_datetime(); jac_send();
    }
    if (ready && resetPending) {
        resetPending = false; count = 0; update(); lastUpdate = now;
    }
    if (ready && now - lastUpdate >= 1000UL) {
        lastUpdate = now; ++count; update();
    }
}
