/*
 * JAC - JSON Automation Console
 * File: TWI.c
 * Description: Interrupt-driven AVR I2C master; derived from libNoter TWI v1.2.
 * Author: Paul Duke
 * Created: 2011-03-18 (original TWI v1.2)
 * Project: https://github.com/pduke/JAC
 * SPDX-License-Identifier: MIT
 */
#include "TWI.h"
#include <avr/io.h>
#include <avr/interrupt.h>
#include <util/atomic.h>
#include <util/twi.h>

#define TWI_ENABLE (_BV(TWEN) | _BV(TWINT) | _BV(TWIE))
#define TWI_ACK (TWI_ENABLE | _BV(TWEA))
#define TWI_START (TWI_ENABLE | _BV(TWSTA))
#define TWI_STOP (_BV(TWEN) | _BV(TWINT) | _BV(TWSTO))
#define TWI_RELEASE (_BV(TWEN) | _BV(TWINT))

enum {
    IDLE, START_WRITE, ADDRESS_WRITE, WRITE_DATA,
    START_READ, ADDRESS_READ, READ_DATA, STOPPING, DONE
};

/* Only the foreground starts or aborts a transaction. The ISR advances it.
 * Multi-byte shared state is accessed from foreground in atomic sections.
 */
static volatile uint8_t state;
static volatile uint8_t target, result;
static volatile uint16_t write_len, read_len, written, received;
static volatile uint8_t *buffer;
static uint16_t buffer_capacity, timeout;
static uint32_t started;
static TWI_callback completion;

bool TWI_busy(void) { return state != IDLE; }

TWI_result TWI_init(uint32_t cpu_hz, uint32_t bit_hz, uint8_t *data,
                    uint16_t capacity, uint16_t timeout_ms,
                    TWI_callback callback)
{
    uint32_t ratio, br;
    if (TWI_busy()) return TWI_BUSY;
    if (!cpu_hz || !bit_hz || bit_hz > 400000UL ||
        !data || !capacity || !timeout_ms || !callback)
        return TWI_INVALID;

    /* Round up the divider so SCL is never faster than requested.
     * AVR master mode requires TWBR >= 10; prescaler 1 is sufficient
     * for our 100 kHz bus at supported clock frequencies.
     */
    ratio = cpu_hz / bit_hz + (cpu_hz % bit_hz != 0);
    if (ratio < 36 || ratio > 526) return TWI_INVALID;
    br = (ratio - 16 + 1) / 2;
    ATOMIC_BLOCK(ATOMIC_RESTORESTATE) {
        TWCR = 0;
        TWSR = 0;
        TWBR = (uint8_t)br;
        TWCR = TWI_RELEASE;
        buffer = data;
        buffer_capacity = capacity;
        timeout = timeout_ms;
        completion = callback;
    }
    return TWI_SUCCESS;
}

static TWI_result start(uint8_t address, uint16_t w, uint16_t r,
                        uint32_t now_ms)
{
    if (TWI_busy()) return TWI_BUSY;
    if (!completion || address < 0x08 || address > 0x77 ||
        (!w && !r) || w > buffer_capacity || r > buffer_capacity)
        return TWI_INVALID;

    ATOMIC_BLOCK(ATOMIC_RESTORESTATE) {
        target = address;
        write_len = w;
        read_len = r;
        written = received = 0;
        result = TWI_SUCCESS;
        started = now_ms;
        state = w ? START_WRITE : START_READ;
        TWCR = TWI_START;
    }
    return TWI_SUCCESS;
}

TWI_result TWI_master_start_write(uint8_t address, uint16_t write_bytes,
                                  uint32_t now_ms)
{
    return start(address, write_bytes, 0, now_ms);
}

TWI_result TWI_master_start_read(uint8_t address, uint16_t read_bytes,
                                 uint32_t now_ms)
{
    return start(address, 0, read_bytes, now_ms);
}

TWI_result TWI_master_start_write_then_read(uint8_t address,
                                            uint16_t write_bytes,
                                            uint16_t read_bytes,
                                            uint32_t now_ms)
{
    if (TWI_busy()) return TWI_BUSY;
    if (!write_bytes || !read_bytes) return TWI_INVALID;
    return start(address, write_bytes, read_bytes, now_ms);
}

/* No busy-wait in ISR. STOP completion is observed in foreground. */
static void stop(TWI_result status)
{
    result = (uint8_t)status;
    state = STOPPING;
    TWCR = TWI_STOP;
}

static void write_next(void)
{
    if (written < write_len) {
        TWDR = buffer[written++];
        state = WRITE_DATA;
        TWCR = TWI_ENABLE;
    } else if (read_len) {
        state = START_READ;
        TWCR = TWI_START;
    } else {
        stop(TWI_SUCCESS);
    }
}

static void read_next(void)
{
    /* ACK all but the final byte; the final byte is received with NACK. */
    state = READ_DATA;
    TWCR = (uint16_t)(read_len - received) > 1 ? TWI_ACK : TWI_ENABLE;
}

ISR(TWI_vect)
{
    if (state == IDLE || state == STOPPING || state == DONE) return;
    switch (TW_STATUS) {
    case TW_START:
    case TW_REP_START:
        if (state == START_WRITE) {
            TWDR = (uint8_t)(target << 1);
            state = ADDRESS_WRITE;
        } else if (state == START_READ) {
            TWDR = (uint8_t)((target << 1) | 1u);
            state = ADDRESS_READ;
        } else break;
        TWCR = TWI_ENABLE;
        return;
    case TW_MT_SLA_ACK:
        if (state != ADDRESS_WRITE) break;
        write_next();
        return;
    case TW_MT_DATA_ACK:
        if (state != WRITE_DATA) break;
        write_next();
        return;
    case TW_MR_SLA_ACK:
        if (state != ADDRESS_READ || !read_len) break;
        read_next();
        return;
    case TW_MR_DATA_ACK:
        if (state != READ_DATA || received >= read_len ||
            (uint16_t)(read_len - received) <= 1) break;
        buffer[received++] = TWDR;
        read_next();
        return;
    case TW_MR_DATA_NACK:
        if (state != READ_DATA || received >= read_len) break;
        buffer[received++] = TWDR;
        stop(received == read_len ? TWI_SUCCESS : TWI_UNEXPECTED_STATUS);
        return;
    case TW_MT_SLA_NACK:
        if (state != ADDRESS_WRITE) break;
        stop(TWI_ADDRESS_NACK);
        return;
    case TW_MR_SLA_NACK:
        if (state != ADDRESS_READ) break;
        stop(TWI_ADDRESS_NACK);
        return;
    case TW_MT_DATA_NACK:
        if (state != WRITE_DATA) break;
        stop(TWI_DATA_NACK);
        return;
    case TW_MT_ARB_LOST:
        /* Another master owns the bus; do not issue STOP or retry. */
        result = TWI_ARBITRATION_LOST;
        TWCR = TWI_RELEASE;
        state = DONE;
        return;
    case TW_BUS_ERROR:
        stop(TWI_BUS_ERROR);
        return;
    default:
        break;
    }
    stop(TWI_UNEXPECTED_STATUS);
}

void TWI_poll(uint32_t now_ms)
{
    TWI_callback callback = 0;
    TWI_result status = TWI_SUCCESS;
    uint8_t address = 0;
    uint16_t count = 0;

    ATOMIC_BLOCK(ATOMIC_RESTORESTATE) {
        if (state == STOPPING && !(TWCR & _BV(TWSTO))) {
            state = DONE;
        } else if (state != IDLE && state != DONE &&
                   now_ms - started >= timeout) {
            /* Includes stuck STOP, bus held low and missing interrupts.
             * Release our peripheral; a device holding the bus low may
             * still require external recovery. Never retry indefinitely.
             */
            TWCR = 0;
            TWCR = TWI_RELEASE;
            result = TWI_TIMEOUT;
            state = DONE;
        }
        if (state == DONE) {
            address = target;
            status = (TWI_result)result;
            count = received;
            callback = completion;
            state = IDLE;
        }
    }
    if (callback) callback(address, status, count);
}
