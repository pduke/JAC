#ifndef JAC_MOCK_PGMSPACE_H
#define JAC_MOCK_PGMSPACE_H
#define PROGMEM
/* JAC - Paul Duke - MIT; host-only flash access shim. */
#define PSTR(s) (s)
#define pgm_read_byte(p) (*(const unsigned char *)(p))
#define strcmp_P(a,b) strcmp(a,b)

#endif
