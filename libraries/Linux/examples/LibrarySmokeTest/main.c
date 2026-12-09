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
#include <fcntl.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include <linux/gpio.h>
#include <limits.h>
static bool ready, paintPending, resetPending, enabled;
static int led_fd = -1;
static int led_error;

/* GPIO belongs to the demo, not the JAC transport or common core. */
static int led_open(const char *chip, unsigned line) {
    struct gpiohandle_request req = {0};
    int fd = open(chip, O_RDONLY | O_CLOEXEC);
    if (fd < 0) return -1;
    req.lineoffsets[0] = line;
    req.lines = 1;
    req.flags = GPIOHANDLE_REQUEST_OUTPUT;
    req.default_values[0] = 0;
    snprintf(req.consumer_label, sizeof req.consumer_label, "JAC demo LED");
    int result = ioctl(fd, GPIO_GET_LINEHANDLE_IOCTL, &req);
    int saved = errno;
    close(fd);
    if (result < 0) { errno = saved; return -1; }
    led_fd = req.fd;
    return 0;
}
static int led_set(bool on) {
    struct gpiohandle_data data = {0};
    if (led_fd < 0) return 0;
    data.values[0] = on;
    return ioctl(led_fd, GPIOHANDLE_SET_LINE_VALUES_IOCTL, &data);
}
static void led_close(void) {
    if (led_fd >= 0) {
        if (led_set(false) < 0) perror("GPIO LED off");
        close(led_fd);
        led_fd = -1;
    }
}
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
    jac_addswitch(3, led_fd >= 0 ? "Board LED" : "Software LED");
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
            bool next;
            if (jac_value_is(value,JAC_ON)) next = true;
            else if (jac_value_is(value,JAC_OFF)) next = false;
            else return;
            if (led_set(next) < 0) { led_error = errno; return; }
            enabled = next;
            printf("%s LED: %s\n", led_fd >= 0 ? "Board" : "Software", enabled ? JAC_ON : JAC_OFF);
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
    if (argc != 2 && argc != 4) {
        fprintf(stderr,"Usage: %s DEVICE [GPIOCHIP LINE]\n",argv[0]); return 2;
    }
    if (argc == 4) {
        char *end;
        errno = 0;
        unsigned long line = strtoul(argv[3], &end, 10);
        if (argv[3][0] < '0' || argv[3][0] > '9' || *end || errno || line > UINT_MAX) {
            fprintf(stderr,"Invalid GPIO line: %s\n",argv[3]); return 2;
        }
        if (led_open(argv[2], (unsigned)line) < 0) { perror(argv[2]); return 1; }
    }
    if (jac_serial_open(argv[1],115200,8,'N',1,'N') < 0) { perror(argv[1]); led_close(); return 1; }
    signal(SIGINT,quit); signal(SIGTERM,quit);
    lastProbe = millis() - 1000U;
    while (!stop && !jac_serial_error() && !led_error) {
        loop();
        const struct timespec delay = {0,10000000};
        nanosleep(&delay,NULL);
    }
    int error = jac_serial_error();
    jac_serial_close();
    led_close();
    if (led_error) { fprintf(stderr,"GPIO LED: %s\n",strerror(led_error)); return 1; }
    if (error) { fprintf(stderr,"Serial transport: %s\n",strerror(error)); return 1; }
    return 0;
}
