/* JAC - JSON Automation Console
 * File: main.c
 * Description: Native Linux library smoke test.
 * Author: Paul Duke
 * Created: 2026-12-08
 * SPDX-License-Identifier: MIT
 */
#include "jac-client.h"
#include "jac-serial.h"
#include "jac-tcp.h"
#include "jac-connection.h"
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
static bool ready, paintPending, resetPending, enabled, session;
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
static void send_request(void) { jac_send(); }
static uint32_t count;
static void paint(void) {
    jac_blank(); send_request();

    // Center the heading across the available width.
    jac_addtext(0, "JAC library smoke test");
    jac_size(JAC_LARGE); jac_weight(1); jac_gravity(JAC_CENTER); send_request();
    jac_newline(); send_request();
    jac_addline(); send_request();
    jac_addspace(); jac_height(JAC_SMALL); send_request();

    // Center the counter label and its larger numeric display.
    jac_addtext(0, "Counter");
    jac_weight(1); jac_gravity(JAC_CENTER); send_request();
    jac_newline(); send_request();
    jac_addtext(1, "0");
    jac_size(JAC_LARGE); jac_weight(1); jac_gravity(JAC_CENTER); send_request();
    jac_newline(); send_request();
    jac_addspace(); jac_height(JAC_MEDIUM); send_request();
    jac_addline(); send_request();
    jac_addspace(); jac_height(JAC_SMALL); send_request();

    // Flexible outer and middle spaces keep the controls balanced.
    jac_addspace(); jac_weight(1); send_request();
    jac_addbutton(2, "Reset counter"); send_request();
    jac_addspace(); jac_weight(1); send_request();
    jac_addswitch(3, led_fd >= 0 ? "Board LED" : "Software LED");
    jac_state(enabled ? JAC_ON : JAC_OFF); send_request();
    jac_addspace(); jac_weight(1); send_request();
    jac_newline(); send_request();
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
    if (action == JAC_CONNECT && field == JAC_END) {
        ready = false; paintPending = false; session = true;
        lastProbe = millis() - 1000U;
    } else if (action == JAC_DISCONNECT && field == JAC_END) {
        ready = false; paintPending = false; session = false;
    } else if (action == JAC_DATETIME && field == JAC_END && session) {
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
    uint32_t now = millis();
    bool changed = false;
    /* Application state advances even without a transport or console. */
    if (resetPending) { resetPending = false; count = 0; lastUpdate = now; changed = true; }
    uint32_t elapsed = now - lastUpdate;
    if (elapsed >= 1000U) {
        count += elapsed / 1000U; lastUpdate += (elapsed / 1000U) * 1000U; changed = true;
    }
    if (jac_connection_poll()) {
        ready = false; paintPending = false; session = true; lastProbe = now - 1000U;
    }
    if (!jac_connection_connected()) { ready = false; paintPending = false; session = false; return; }
    jac_poll();
    if (!jac_connection_connected()) return;
    if (paintPending && session) {
        paintPending = false; ready = true; paint();
        if (ready && jac_connection_connected()) update();
    } else if (session && !ready && now - lastProbe >= 1000U) {
        lastProbe = now; jac_datetime(); jac_send();
    } else if (ready && changed) update();
}

int main(int argc, char **argv) {
    bool tcp = argc>1 && !strcmp(argv[1],"--tcp");
    bool bluetooth = argc>1 && !strcmp(argv[1],"--bluetooth");
    bool spp=false;
    int arg=1;
    unsigned long port=0;
    if(tcp||bluetooth)++arg;
    if(bluetooth && (arg==argc || argv[arg][0]<'0' || argv[arg][0]>'9'))spp=true;
    if(tcp || (bluetooth&&!spp)) {
        if(arg>=argc)goto usage;
        char *end;errno=0;port=strtoul(argv[arg],&end,10);
        if(argv[arg][0]<'0'||argv[arg][0]>'9'||*end||errno||!port||port>(bluetooth?30:65535))goto usage;
        ++arg;
    }
    const char *device=NULL;
    if(!tcp&&!bluetooth) {if(arg>=argc)goto usage;device=argv[arg++];}
    if(argc-arg!=0 && argc-arg!=2)goto usage;
    if(argc-arg==2) {
        char *end;errno=0;unsigned long line=strtoul(argv[arg+1],&end,10);
        if(argv[arg+1][0]<'0'||argv[arg+1][0]>'9'||*end||errno||line>UINT_MAX)goto usage;
        if(led_open(argv[arg],(unsigned)line)<0){perror(argv[arg]);return 1;}
    }
    if ((tcp?jac_connection_tcp((unsigned)port):spp?jac_connection_spp():bluetooth?jac_connection_bluetooth((unsigned)port):jac_connection_serial(device,115200,8,'N',1,'N'))<0) {
        perror(tcp?"TCP":bluetooth?"Bluetooth":device);led_close();return 1;
    }
    if(tcp)printf("Waiting for TCP connection on port %lu\n",port);
    if(spp)printf("Waiting for Bluetooth SPP connection\n");
    else if(bluetooth)printf("Waiting for Bluetooth RFCOMM connection on channel %lu\n",port);
    fflush(stdout);
    signal(SIGINT,quit); signal(SIGTERM,quit);
    lastUpdate = millis();
    while (!stop && !led_error) {
        loop();
        const struct timespec delay = {0,10000000};
        nanosleep(&delay,NULL);
    }
    jac_connection_close();
    led_close();
    if (led_error) { fprintf(stderr,"GPIO LED: %s\n",strerror(led_error)); return 1; }
    return 0;
usage:
    fprintf(stderr,"Usage: LibrarySmokeTest DEVICE [GPIOCHIP LINE]\n"
                   "       LibrarySmokeTest --tcp PORT [GPIOCHIP LINE]\n"
                   "       LibrarySmokeTest --bluetooth [GPIOCHIP LINE]\n"
                   "       LibrarySmokeTest --bluetooth CHANNEL [GPIOCHIP LINE] (direct test)\n");
    return 2;
}
