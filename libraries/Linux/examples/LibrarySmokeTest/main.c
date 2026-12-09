/* JAC - JSON Automation Console
 * File: main.c
 * Description: Native Linux library smoke test.
 * Author: Paul Duke
 * Created: 2026-12-08
 * SPDX-License-Identifier: MIT
 */
#include "jac-client.h"
#include "jac-serial.h"
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <signal.h>
#include <errno.h>
static bool ready, paintPending, resetPending, enabled;
static uint32_t lastProbe, lastUpdate;
static volatile sig_atomic_t stop;
static void quit(int sig) { (void)sig; stop = 1; }
static uint32_t millis(void) {
    struct timespec t;
    if (clock_gettime(CLOCK_MONOTONIC, &t) < 0) { perror("clock_gettime"); exit(1); }
    return (uint32_t)((uint64_t)t.tv_sec * 1000 + t.tv_nsec / 1000000);
}
static void send_and_poll(void) { jac_send(); jac_poll(); }
static uint32_t count;
static void paint(void) {
    jac_blank(); send_and_poll();

    // Center the heading across the available width.
    jac_addtext(0, "JAC library smoke test");
    jac_size(JAC_LARGE); jac_weight(1); jac_gravity(JAC_CENTER); send_and_poll();
    jac_newline(); send_and_poll();
    jac_addline(); send_and_poll();
    jac_addspace(); jac_height(JAC_SMALL); send_and_poll();

    // Center the counter label and its larger numeric display.
    jac_addtext(0, "Counter");
    jac_weight(1); jac_gravity(JAC_CENTER); send_and_poll();
    jac_newline(); send_and_poll();
    jac_addtext(1, "0");
    jac_size(JAC_LARGE); jac_weight(1); jac_gravity(JAC_CENTER); send_and_poll();
    jac_newline(); send_and_poll();
    jac_addspace(); jac_height(JAC_MEDIUM); send_and_poll();
    jac_addline(); send_and_poll();
    jac_addspace(); jac_height(JAC_SMALL); send_and_poll();

    // Flexible outer and middle spaces keep the controls balanced.
    jac_addspace(); jac_weight(1); send_and_poll();
    jac_addbutton(2, "Reset counter"); send_and_poll();
    jac_addspace(); jac_weight(1); send_and_poll();
    jac_addswitch(3, "Software LED");
    jac_state(enabled ? JAC_ON : JAC_OFF); send_and_poll();
    jac_addspace(); jac_weight(1); send_and_poll();
    jac_newline(); send_and_poll();
}
static void update(void) {
    char digits[11];
    char *p = digits + sizeof digits;
    uint32_t n = count;
    *--p = 0;
    do { *--p = (char)('0' + n % 10); n /= 10; } while (n);
    jac_settext(1, p); jac_send();
}
void jac_receive(uint8_t action, uint16_t id, uint8_t field, const char *value) {
    if (action == JAC_DATETIME && field == JAC_END) {
        if (!ready) paintPending = true;
    } else if (action == JAC_ACTION && ready) {
        if (id == 2 && field == JAC_END) resetPending = true;
        if (id == 3 && field == JAC_STATE && value) {
            if (jac_value_is(value,JAC_ON)) enabled = true;
            else if (jac_value_is(value,JAC_OFF)) enabled = false;
            else return;
            printf("Software LED: %s\n", enabled ? JAC_ON : JAC_OFF);
            fflush(stdout);
        }
    }
}
static void loop(void) {
    jac_poll();
    uint32_t now = millis();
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

int main(int argc, char **argv) {
    if (argc != 2) { fprintf(stderr,"Usage: %s DEVICE\n",argv[0]); return 2; }
    if (jac_serial_open(argv[1],115200,8,'N',1,'N') < 0) { perror(argv[1]); return 1; }
    signal(SIGINT,quit); signal(SIGTERM,quit);
    lastProbe = millis() - 1000U;
    while (!stop && !jac_serial_error()) {
        loop();
        const struct timespec delay = {0,10000000};
        nanosleep(&delay,NULL);
    }
    int error = jac_serial_error();
    jac_serial_close();
    if (error) { fprintf(stderr,"Serial transport: %s\n",strerror(error)); return 1; }
    return 0;
}
