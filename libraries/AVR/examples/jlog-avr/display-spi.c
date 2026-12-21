/* JAC - Paul Duke - MIT; SparkFun COM-09230 (2010), mode 0, MSB first. */
#include "display-spi.h"
#include <avr/io.h>
#if F_CPU > 32000000UL
#error S7S SPI clock must not exceed 250 kHz
#endif
#define CS _BV(PB2)
static const uint8_t *bytes;
static uint8_t index, length;
static uint32_t started;
static bool shifting;

void display_spi_init(void)
{
    PORTB |= CS; /* Set idle level before changing direction. */
    PORTB &= (uint8_t)~(_BV(PB3)|_BV(PB5));
    DDRB |= CS|_BV(PB3)|_BV(PB5);
    DDRB &= (uint8_t)~_BV(PB4);
    SPCR=0;
    (void)SPSR; (void)SPDR; /* Clear stale completion after a fault. */
    SPSR=0;
    SPCR=_BV(SPE)|_BV(MSTR)|_BV(SPR1)|_BV(SPR0); /* F_CPU/128 */
    bytes=0;
}
void display_spi_start(const uint8_t frame[JCLOCK_DISPLAY_BYTES], uint32_t now)
{
    bytes=frame; index=0; length=JCLOCK_DISPLAY_BYTES; shifting=false; started=now;
}
void display_spi_start_brightness(const uint8_t frame[2], uint32_t now)
{
    bytes=frame; index=0; length=2; shifting=false; started=now;
}
DisplayResult display_spi_poll(uint32_t now)
{
    if (!bytes) return DISPLAY_SENT;
    if (!(SPCR&_BV(MSTR))) goto fault;
    if (shifting) {
        if (!(SPSR&_BV(SPIF))) {
            if (now-started>=20UL) goto fault;
            return DISPLAY_BUSY;
        }
        (void)SPDR; /* Read after SPSR to clear SPIF. */
        shifting=false;
        ++index;
        /* Three packets: reset, four characters, punctuation command. */
        if (index==length || (length==JCLOCK_DISPLAY_BYTES && (index==1 || index==5))) PORTB|=CS;
        if (index==length) { bytes=0; return DISPLAY_SENT; }
        started=now; /* Give the display firmware time to process the byte. */
    } else if (now-started>=1UL) {
        PORTB &= (uint8_t)~CS;
        SPDR=bytes[index];
        shifting=true; started=now;
    }
    return DISPLAY_BUSY;
fault:
    display_spi_init(); /* Restore deselected bus and permit retry. */
    return DISPLAY_FAULT;
}
