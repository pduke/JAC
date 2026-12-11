/* JAC - JSON Automation Console
 * File: jac-serial.c
 * Description: Shared Linux stream transport with managed nonblocking output.
 * Author: Paul Duke | Created: 2026-12-08
 * SPDX-License-Identifier: MIT
 */
#define _DEFAULT_SOURCE
#include "jac-serial.h"
#include "jac-client.h"
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <termios.h>
#include <time.h>
#include <unistd.h>
#include <sys/socket.h>
#include "jac-linux-stream.h"
#ifndef JAC_LINUX_TX_CAPACITY
#define JAC_LINUX_TX_CAPACITY 16384U
#endif
#if JAC_LINUX_TX_CAPACITY < 1
#error JAC_LINUX_TX_CAPACITY must be positive
#endif
static unsigned char tx[JAC_LINUX_TX_CAPACITY];
static size_t tx_head, tx_used;
static int fd = -1, failure, tcp, nonblocking_writes;
static void tx_reset(void) { tx_head = tx_used = 0; }
void jac_linux_stream_nonblocking(int enabled) { nonblocking_writes=enabled; tx_reset(); }
static int fail(int error) { failure = error; errno = error; return -1; }
int jac_linux_stream_busy(void) { return fd >= 0; }
int jac_linux_stream_adopt_socket(int socket_fd) {
    if (fd >= 0) { close(socket_fd); errno = EBUSY; return -1; }
    fd = socket_fd; tcp = 1; failure = 0; tx_reset(); jac_reset_tx(); jac_reset_rx(); return 0;
}
static speed_t speed(unsigned baud) {
    switch (baud) {
    case 9600: return B9600; case 19200: return B19200;
    case 38400: return B38400; case 57600: return B57600;
    case 115200: return B115200; case 230400: return B230400;
    case 4800: return B4800; case 2400: return B2400;
    case 1200: return B1200; default: return 0;
    }
}
int jac_serial_validate(const char *path, unsigned baud, unsigned bits, char parity,
                        unsigned stop, char flow) {
    if (!path || !*path || !speed(baud) || (bits != 7 && bits != 8) ||
        (parity != 'N' && parity != 'E' && parity != 'O') ||
        (stop != 1 && stop != 2) || (flow != 'N' && flow != 'S' && flow != 'H')) {
        errno = EINVAL; return -1;
    }
    return 0;
}
int jac_serial_open(const char *path, unsigned baud, unsigned bits, char parity,
                    unsigned stop, char flow) {
    struct termios t;
    speed_t s = speed(baud);
    if (fd >= 0) { errno = EBUSY; return -1; }
    if (jac_serial_validate(path,baud,bits,parity,stop,flow)<0) return -1;
    fd = open(path, O_RDWR | O_NOCTTY | O_NONBLOCK | O_CLOEXEC);
    if (fd < 0) return fail(errno);
    if (tcgetattr(fd, &t) < 0) goto bad;
    cfmakeraw(&t);
    t.c_cflag &= ~(CSIZE | PARENB | PARODD | CSTOPB | CRTSCTS);
    t.c_cflag |= CLOCAL | CREAD | (bits == 7 ? CS7 : CS8);
    if (parity != 'N') { t.c_cflag |= PARENB; if (parity == 'O') t.c_cflag |= PARODD; }
    if (stop == 2) t.c_cflag |= CSTOPB;
    t.c_iflag &= ~(IXON | IXOFF | IXANY | INPCK | IGNPAR);
    if (parity != 'N') t.c_iflag |= INPCK | IGNPAR;
    if (flow == 'S') t.c_iflag |= IXON | IXOFF;
    if (flow == 'H') t.c_cflag |= CRTSCTS;
    t.c_cc[VMIN] = 1; t.c_cc[VTIME] = 0;
    if (cfsetispeed(&t,s) < 0 || cfsetospeed(&t,s) < 0 || tcsetattr(fd,TCSANOW,&t) < 0) goto bad;
    tcp = 0; failure = 0; tx_reset(); jac_reset_tx(); jac_reset_rx(); return 0;
bad:;
    int error = errno; close(fd); fd = -1; return fail(error);
}
void jac_serial_close(void) {
    if (fd >= 0) close(fd);
    fd = -1; tcp = 0; tx_reset(); jac_reset_tx(); jac_reset_rx();
}
int jac_serial_error(void) { return failure; }
int jac_read(void) {
    unsigned char ch;
    if (fd < 0 || failure) return -1;
    ssize_t n = read(fd,&ch,1);
    if (n == 1) return ch;
    if (n == 0) return fail(EIO);
    if (errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR) return -1;
    return fail(errno);
}
/* At most one ring's worth per poll; never wait for output readiness. */
int jac_linux_stream_flush(void) {
    if (fd < 0 || failure || !nonblocking_writes || !tx_used) return 0;
    while (tx_used) {
        size_t nbytes = sizeof tx - tx_head;
        if (nbytes > tx_used) nbytes = tx_used;
        ssize_t n = tcp ? send(fd,tx + tx_head,nbytes,MSG_NOSIGNAL)
                        : write(fd,tx + tx_head,nbytes);
        if (n > 0) {
            tx_head = (tx_head + (size_t)n) % sizeof tx;
            tx_used -= (size_t)n;
            continue;
        }
        if (n < 0 && (errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR)) return 0;
        return fail(n < 0 ? errno : EIO);
    }
    return 0;
}
static long long millis(void) {
    struct timespec t;
    if (clock_gettime(CLOCK_MONOTONIC,&t) < 0) return -1;
    return (long long)t.tv_sec * 1000 + t.tv_nsec / 1000000;
}
int jac_write(uint8_t ch) {
    if (fd < 0) return fail(EBADF);
    if (failure) return fail(failure);
    if (nonblocking_writes) {
        if (tx_used == sizeof tx) return fail(ENOBUFS);
        tx[(tx_head + tx_used) % sizeof tx] = ch;
        ++tx_used;
        return 0;
    }
    long long start = millis();
    if (start < 0) return fail(errno);
    for (;;) {
        ssize_t n = tcp ? send(fd,&ch,1,MSG_NOSIGNAL) : write(fd,&ch,1);
        if (n == 1) return 0;
        if (n < 0 && errno != EAGAIN && errno != EWOULDBLOCK && errno != EINTR) return fail(errno);
        long long now = millis();
        if (now < 0) return fail(errno);
        if (now - start >= 250) return fail(ETIMEDOUT);
        struct pollfd p = {fd,POLLOUT,0};
        int r = poll(&p,1,(int)(250 - (now-start)));
        if (r < 0 && errno != EINTR) return fail(errno);
        if (r > 0 && (p.revents & (POLLERR|POLLHUP|POLLNVAL))) return fail(EIO);
    }
}
