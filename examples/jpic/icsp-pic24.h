/* JAC - Paul Duke - MIT. PIC24FJ64GA002 read-only ICSP. */
#ifndef JPIC_ICSP_PIC24_H
#define JPIC_ICSP_PIC24_H
#include "icsp.h"
enum { PIC24FJ64GA002_ID=0x0447 };
/* PIC24 serial half-period; Pico implementation uses CPU cycles. */
void io_wait_pic24_half(void);
uint64_t io_pic24_now_us(void);
void io_pic24_page_start(void);
icsp_identity icsp_pic24_probe(void);
bool icsp_pic24_confirm(icsp_identity first, icsp_identity second);
enum { PIC24_SAMPLE_WORDS=16, PIC24_CW2=0xabfc, PIC24_CW1=0xabfe,
       PIC24_LAST_CODE=0xabfa };
typedef struct {
    icsp_identity id;
    uint16_t cw1, cw2;
    uint32_t flash[PIC24_SAMPLE_WORDS], last_word;
} pic24_snapshot;
bool icsp_pic24_inspect(pic24_snapshot *snapshot);
bool icsp_pic24_same_snapshot(const pic24_snapshot *a,const pic24_snapshot *b);
enum { PIC24_TEST_PAGE=0xa400, PIC24_PAGE_WORDS=512, PIC24_ROW_WORDS=64,
       PIC24_TEST_PATTERN=0xa55ac3 };
typedef enum {
    PIC24_TEST_OK, PIC24_TEST_TARGET, PIC24_TEST_CONFIG, PIC24_TEST_NOT_BLANK,
    PIC24_TEST_WRITE_NVM, PIC24_TEST_WRITE_VERIFY, PIC24_TEST_ERASE_NVM,
    PIC24_TEST_ERASE_VERIFY, PIC24_TEST_FINAL
} pic24_test_status;
typedef struct {
    pic24_test_status status;
    uint32_t address, actual;
    uint16_t nvmcon;
} pic24_test_result;
pic24_test_result icsp_pic24_flash_selftest(void);
/* Exclude the final row (shared with configuration words). */
enum { PIC24_IMAGE_ROWS=343, PIC24_IMAGE_CW1=0x3f7f, PIC24_IMAGE_CW2=0x79ff };
typedef enum {
    PIC24_IMAGE_OK, PIC24_IMAGE_TARGET, PIC24_IMAGE_CONFIG, PIC24_IMAGE_EMPTY,
    PIC24_IMAGE_CONFLICT, PIC24_IMAGE_NVM, PIC24_IMAGE_VERIFY, PIC24_IMAGE_FINAL, PIC24_IMAGE_ERASE
} pic24_image_status;
typedef struct {
    pic24_image_status status;
    unsigned rows_written;
    uint64_t erase_us, row_nvm_us, verify_us;
    uint32_t address, actual;
    uint16_t nvmcon;
} pic24_image_result;
pic24_image_result icsp_pic24_write_image(const uint32_t *words,const bool *rows);
pic24_image_result icsp_pic24_replace_image(const uint32_t *words,const bool *rows);
#endif
