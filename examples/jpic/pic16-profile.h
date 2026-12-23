/* JAC - Paul Duke - MIT. Fixed PIC16F18446 image geometry and configuration. */
#ifndef JPIC_PIC16_PROFILE_H
#define JPIC_PIC16_PROFILE_H
#include <stdint.h>
enum { PIC16_ROWS=512, PIC16_ROW_WORDS=32, PIC16_WORDS=16384 };
/* HFINT1 initial clock, external oscillator off, WDTE off.
 * LVP on, no code/write protection, boot/storage reservations off. */
static const uint16_t pic16_profile[5]={0x3fec,0x3fff,0x3f9f,0x3fff,0x3fff};
#endif
