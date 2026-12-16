/* JAC - Paul Duke - MIT */
#ifndef JAC_SERIAL_BAUD_H
#define JAC_SERIAL_BAUD_H
/* Linux-specific arbitrary baud configuration. Returns 0 or -1 with errno. */
int jac_serial_set_custom_baud(int fd, unsigned baud);
#endif
