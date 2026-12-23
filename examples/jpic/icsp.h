/* JAC - Paul Duke - MIT. PIC18-Q43 ICSP development probe. */
#ifndef JPIC_ICSP_H
#define JPIC_ICSP_H
#include <stdbool.h>
#include <stdint.h>
enum { ICSP_CLK=18, ICSP_DAT=19, ICSP_MCLR=15 };
enum { PIC18F27Q43_ID=0x7480, PIC16F18446_ID=0x30d4 };
typedef struct {
    uint16_t device, revision;
} icsp_identity;
enum { CONFIG_COUNT=10, DCI_COUNT=5, SAMPLE_WORDS=16 };
typedef struct {
    icsp_identity id;
    uint8_t config[CONFIG_COUNT];
    uint16_t dci[DCI_COUNT];
    uint16_t flash[SAMPLE_WORDS];
    uint16_t last_word;
} icsp_snapshot;
void icsp_init(void);
icsp_identity icsp_probe(void);
/* PIC16F18446 read-only identification, DS40001970A. */
icsp_identity icsp_pic16_probe(void);
bool icsp_pic16_confirm(icsp_identity first, icsp_identity second);
enum { PIC16_CONFIG_COUNT=5 };
typedef struct {
    icsp_identity id;
    uint16_t config[PIC16_CONFIG_COUNT], dci[DCI_COUNT], flash[SAMPLE_WORDS], last_word;
} icsp_pic16_snapshot;
bool icsp_pic16_inspect(icsp_pic16_snapshot *snapshot);
bool icsp_inspect(icsp_snapshot *snapshot);
bool icsp_same_snapshot(const icsp_snapshot *a, const icsp_snapshot *b);
bool icsp_geometry_ok(const icsp_snapshot *snapshot);
typedef enum {
    ICSP_TEST_OK, ICSP_TEST_TARGET, ICSP_TEST_NOT_BLANK,
    ICSP_TEST_WRITE_VERIFY, ICSP_TEST_ERASE_VERIFY, ICSP_TEST_CONFIG_CHANGED
} icsp_test_status;
typedef struct {
    icsp_test_status status;
    uint32_t address;
    uint16_t actual;
} icsp_test_result;
/* Explicitly destructive only to the verified-blank final PFM page. */
icsp_test_result icsp_flash_selftest(void);
/* PIC16: only the initially blank final 32-word row. */
icsp_test_result icsp_pic16_flash_selftest(void);
/* Update 05 first-image writer: 512 pages of 128 words each.
 * Only the verified heartbeat configuration profile is permitted. */
enum { PIC_PAGES=512, PAGE_WORDS=128 };
typedef enum { IMAGE_OK, IMAGE_TARGET, IMAGE_CONFLICT, IMAGE_VERIFY,
               IMAGE_CONFIG, IMAGE_EMPTY, IMAGE_ERASE } icsp_image_status;
typedef struct {
    icsp_image_status status;
    uint32_t address;
    uint16_t actual, expected;
    unsigned words_written;
} icsp_image_result;
icsp_image_result icsp_write_image(const uint16_t *words, const bool *pages);
/* Explicit PFM-only bulk erase and write. Fast mode verifies image pages once
 * after programming; diagnostic full mode also blank-checks all flash,
 * verifies individual writes, then scans all flash. Requires already
 * configured heartbeat profile; never writes configuration. */
icsp_image_result icsp_replace_image(const uint16_t *words, const bool *pages, bool full);
/* PIC16 fixed-profile image writer; explicit bulk erase PFM only. */
icsp_image_result icsp_pic16_write_image(const uint16_t *words,const bool *rows,bool erase);
/* Board backend. Output low for MCLR; release to its external pull-up. */
void io_init(unsigned pin);
void io_dir(unsigned pin, bool output);
void io_put(unsigned pin, bool value);
bool io_get(unsigned pin);
void io_wait_us(uint32_t us);
/* Board status indication at the start of a programming group, no delay. */
void io_program_progress(void);
#endif
