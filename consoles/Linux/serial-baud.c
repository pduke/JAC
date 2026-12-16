/* JAC - Paul Duke - MIT
 * Linux termios2 permits rates such as 250000 without a libc B250000.
 * Keep kernel termios declarations separate from libc <termios.h>.
 */
#include "serial-baud.h"
#include <asm/termbits.h>
#include <sys/ioctl.h>
#include <errno.h>

int jac_serial_set_custom_baud(int fd, unsigned baud)
{
    struct termios2 t;
    if (ioctl(fd, TCGETS2, &t) < 0) return -1;
    t.c_cflag = (t.c_cflag & ~(CBAUD | CIBAUD)) | BOTHER;
    t.c_ispeed = t.c_ospeed = baud;
    if (ioctl(fd, TCSETS2, &t) < 0 || ioctl(fd, TCGETS2, &t) < 0) return -1;
    /* No silent fallback to a different driver-reported speed. */
    if (t.c_ispeed != baud || t.c_ospeed != baud) { errno = EINVAL; return -1; }
    return 0;
}
