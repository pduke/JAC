/*
 * JAC - JSON Automation Console
 * File: TWI.h
 * Description: Interrupt-driven AVR I2C master interface.
 * Author: Paul Duke
 * Created: 2011-03-18 (original TWI v1.2)
 * Project: https://github.com/pduke/JAC
 * SPDX-License-Identifier: MIT
 */
#ifndef JAC_AVR_TWI_H
#define JAC_AVR_TWI_H
#include <stdbool.h>
#include <stdint.h>

typedef enum {
    TWI_SUCCESS = 0,
    TWI_BUSY,
    TWI_INVALID,
    TWI_ADDRESS_NACK,
    TWI_DATA_NACK,
    TWI_ARBITRATION_LOST,
    TWI_BUS_ERROR,
    TWI_TIMEOUT,
    TWI_UNEXPECTED_STATUS
} TWI_result;

/* Completion is delivered in foreground from TWI_poll(), never in the ISR.
 * read_bytes is the count received, including a partial read on failure.
 * The caller owns the buffer and must not access it while TWI_busy() is true.
 */
typedef void (*TWI_callback)(uint8_t address, TWI_result result,
                             uint16_t read_bytes);

/* Uses hardware TWI with prescaler 1. No GPIO pull-ups or timers configured.
 * Supply external pull-ups, a persistent buffer, and a nonzero timeout.
 * All public calls are foreground-only, with interrupts normally enabled.
 * A NULL callback is rejected: completion/error must be observable.
 */
TWI_result TWI_init(uint32_t cpu_hz, uint32_t bit_hz, uint8_t *buffer,
                    uint16_t capacity, uint16_t timeout_ms,
                    TWI_callback callback);

/* Addresses are ordinary, unshifted 7-bit I2C addresses (0x08..0x77).
 * Write bytes are supplied in buffer[0..write_bytes-1]. Read bytes overwrite
 * buffer starting at offset 0. Each length must fit the buffer independently.
 * SUCCESS from a start call means accepted, not completed.
 * Pass the current monotonic millisecond tick to starts and poll frequently.
 */
TWI_result TWI_master_start_write(uint8_t address, uint16_t write_bytes,
                                  uint32_t now_ms);
TWI_result TWI_master_start_read(uint8_t address, uint16_t read_bytes,
                                 uint32_t now_ms);
TWI_result TWI_master_start_write_then_read(uint8_t address,
                                            uint16_t write_bytes,
                                            uint16_t read_bytes,
                                            uint32_t now_ms);
bool TWI_busy(void);
void TWI_poll(uint32_t now_ms);
#endif
