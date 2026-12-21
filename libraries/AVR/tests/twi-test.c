/*
 * JAC - JSON Automation Console
 * File: twi-test.c
 * Description: Host simulation of the AVR I2C master state machine.
 * Author: Paul Duke
 * Created: 2026-12-20
 * SPDX-License-Identifier: MIT
 */
#include "TWI.h"
#include <avr/io.h>
#include <util/twi.h>
#include <stdio.h>
#include <stdlib.h>

volatile uint8_t TWBR,TWSR,TWCR,TWDR;
void TWI_vect(void);
static unsigned checks, callbacks;
static uint8_t address;
static TWI_result result;
static uint16_t count;
static uint8_t guarded[10];
static uint8_t *const data = guarded + 1;
static bool restart;
#define CHECK(x) do { ++checks; if (!(x)) { \
    fprintf(stderr, "TWI test line %d: %s\n", __LINE__, #x); exit(1); \
} } while (0)

static void complete(uint8_t a, TWI_result r, uint16_t n)
{
    CHECK(!TWI_busy());
    ++callbacks; address=a; result=r; count=n;
    if (restart) {
        restart=false;
        CHECK(TWI_master_start_read(0x68, 1, 20)==TWI_SUCCESS);
    }
}
static void event(uint8_t status, uint8_t byte)
{
    unsigned before=callbacks;
    TWSR=status|3u; /* Status mask ignores prescaler bits. */
    TWDR=byte;
    TWI_vect();
    CHECK(callbacks==before); /* Never call application code in ISR. */
    CHECK(guarded[0]==0xA5 && guarded[9]==0x5A);
}
static void finish(TWI_result expected, uint8_t a, uint16_t n, uint32_t now)
{
    unsigned before=callbacks;
    CHECK(TWI_busy());
    if (TWCR & _BV(TWSTO)) {
        TWI_poll(now);
        CHECK(TWI_busy() && callbacks==before);
        TWCR &= (uint8_t)~_BV(TWSTO); /* Hardware clears STOP. */
    }
    TWI_poll(now);
    CHECK(callbacks==before+1 && result==expected && address==a && count==n);
    CHECK(!TWI_busy());
    TWI_poll(now+1);
    CHECK(callbacks==before+1);
}
static void begin_write(uint8_t a, uint16_t n, uint32_t now)
{
    CHECK(TWI_master_start_write(a,n,now)==TWI_SUCCESS);
    CHECK(TWCR & _BV(TWSTA));
    event(TW_START,0);
    CHECK(TWDR==(uint8_t)(a<<1));
}
static void begin_read(uint8_t a, uint16_t n, uint32_t now)
{
    CHECK(TWI_master_start_read(a,n,now)==TWI_SUCCESS);
    CHECK(TWCR & _BV(TWSTA));
    event(TW_START,0);
    CHECK(TWDR==(uint8_t)((a<<1)|1));
}

int main(void)
{
    guarded[0]=0xA5; guarded[9]=0x5A;
    CHECK(TWI_master_start_read(0x68,1,0)==TWI_INVALID);
    CHECK(TWI_init(0,100000,data,8,10,complete)==TWI_INVALID);
    CHECK(TWI_init(16000000,0,data,8,10,complete)==TWI_INVALID);
    CHECK(TWI_init(16000000,100000,0,8,10,complete)==TWI_INVALID);
    CHECK(TWI_init(16000000,100000,data,0,10,complete)==TWI_INVALID);
    CHECK(TWI_init(16000000,100000,data,8,0,complete)==TWI_INVALID);
    CHECK(TWI_init(16000000,100000,data,8,10,0)==TWI_INVALID);
    CHECK(TWI_init(16000000,1000,data,8,10,complete)==TWI_INVALID);
    CHECK(TWI_init(16000000,500000,data,8,10,complete)==TWI_INVALID);
    CHECK(TWI_init(7372800,400000,data,8,10,complete)==TWI_INVALID);
    CHECK(TWI_init(18432000,100000,data,8,10,complete)==TWI_SUCCESS);
    CHECK(TWBR==85 && TWSR==0);
    CHECK(TWI_init(16000000,100000,data,8,10,complete)==TWI_SUCCESS);
    CHECK(TWBR==72 && TWSR==0 && !TWI_busy());
    CHECK(TWI_master_start_write(0x07,1,0)==TWI_INVALID);
    CHECK(TWI_master_start_read(0x78,1,0)==TWI_INVALID);
    CHECK(TWI_master_start_write(0x68,0,0)==TWI_INVALID);
    CHECK(TWI_master_start_read(0x68,0,0)==TWI_INVALID);
    CHECK(TWI_master_start_write(0x68,9,0)==TWI_INVALID);
    CHECK(TWI_master_start_read(0x68,9,0)==TWI_INVALID);
    CHECK(TWI_master_start_write_then_read(0x68,1,9,0)==TWI_INVALID);
    CHECK(TWI_master_start_write_then_read(0x68,9,1,0)==TWI_INVALID);
    CHECK(TWI_master_start_write_then_read(0x68,0,1,0)==TWI_INVALID);
    CHECK(TWI_master_start_write_then_read(0x68,1,0,0)==TWI_INVALID);
    CHECK(!TWI_busy() && callbacks==0);

    data[0]=0xAB; data[1]=0xCD;
    begin_write(0x71,2,0);
    CHECK(TWI_master_start_read(0x68,1,0)==TWI_BUSY);
    CHECK(TWI_init(16000000,100000,data,8,10,complete)==TWI_BUSY);
    event(TW_MT_SLA_ACK,0); CHECK(TWDR==0xAB);
    event(TW_MT_DATA_ACK,0); CHECK(TWDR==0xCD);
    event(TW_MT_DATA_ACK,0); CHECK(TWCR & _BV(TWSTO));
    CHECK(!(TWCR & _BV(TWIE)));
    finish(TWI_SUCCESS,0x71,0,1);

    begin_read(0x68,1,2);
    event(TW_MR_SLA_ACK,0); CHECK(!(TWCR & _BV(TWEA)));
    event(TW_MR_DATA_NACK,0x42); CHECK(data[0]==0x42);
    finish(TWI_SUCCESS,0x68,1,3);

    data[0]=0;
    CHECK(TWI_master_start_write_then_read(0x68,1,8,4)==TWI_SUCCESS);
    event(TW_START,0); CHECK(TWDR==0xD0);
    event(TW_MT_SLA_ACK,0); CHECK(TWDR==0);
    event(TW_MT_DATA_ACK,0); CHECK(TWCR & _BV(TWSTA));
    event(TW_REP_START,0); CHECK(TWDR==0xD1);
    event(TW_MR_SLA_ACK,0);
    for (uint8_t i=0;i<7;++i) {
        CHECK(TWCR & _BV(TWEA));
        event(TW_MR_DATA_ACK,(uint8_t)(0x10+i));
        CHECK(data[i]==(uint8_t)(0x10+i));
    }
    CHECK(!(TWCR & _BV(TWEA)));
    event(TW_MR_DATA_NACK,0x17); CHECK(data[7]==0x17);
    finish(TWI_SUCCESS,0x68,8,5);

    begin_write(0x71,1,10); event(TW_MT_SLA_NACK,0);
    finish(TWI_ADDRESS_NACK,0x71,0,11);
    begin_read(0x68,1,12); event(TW_MR_SLA_NACK,0);
    finish(TWI_ADDRESS_NACK,0x68,0,13);
    begin_write(0x71,1,14); event(TW_MT_SLA_ACK,0); event(TW_MT_DATA_NACK,0);
    finish(TWI_DATA_NACK,0x71,0,15);
    begin_write(0x71,1,16); event(TW_MT_ARB_LOST,0);
    CHECK(!(TWCR & (_BV(TWSTA)|_BV(TWSTO)|_BV(TWIE))));
    finish(TWI_ARBITRATION_LOST,0x71,0,17);
    begin_write(0x71,1,18); event(TW_BUS_ERROR,0);
    finish(TWI_BUS_ERROR,0x71,0,19);
    begin_read(0x68,2,20); event(TW_MR_SLA_ACK,0);
    event(TW_MR_DATA_NACK,0x90);
    finish(TWI_UNEXPECTED_STATUS,0x68,1,21);
    begin_read(0x68,1,22); event(TW_MR_SLA_ACK,0);
    event(TW_MR_DATA_ACK,0xFF);
    finish(TWI_UNEXPECTED_STATUS,0x68,0,23);

    /* Missing interrupt and timer rollover. */
    CHECK(TWI_master_start_read(0x68,1,UINT32_MAX-5)==TWI_SUCCESS);
    unsigned before=callbacks;
    TWI_poll(3); CHECK(TWI_busy() && callbacks==before);
    TWI_poll(4); CHECK(!TWI_busy() && callbacks==before+1 && result==TWI_TIMEOUT);
    CHECK(!(TWCR & (_BV(TWIE)|_BV(TWSTA)|_BV(TWSTO))));

    /* Stuck STOP; timeout and successful subsequent transaction. */
    begin_write(0x71,1,30); event(TW_MT_SLA_ACK,0); event(TW_MT_DATA_ACK,0);
    before=callbacks;
    TWI_poll(39); CHECK(TWI_busy() && callbacks==before);
    TWI_poll(40); CHECK(!TWI_busy() && callbacks==before+1 && result==TWI_TIMEOUT);
    begin_read(0x68,2,41); event(TW_MR_SLA_ACK,0); event(TW_MR_DATA_ACK,0x12);
    TWI_poll(51); CHECK(!TWI_busy() && result==TWI_TIMEOUT && count==1);
    begin_read(0x68,1,52); event(TW_MR_SLA_ACK,0); event(TW_MR_DATA_NACK,0x34);
    finish(TWI_SUCCESS,0x68,1,53);

    /* The completion handler may schedule the next transaction. */
    begin_write(0x71,1,19); event(TW_MT_SLA_ACK,0); event(TW_MT_DATA_ACK,0);
    TWCR &= (uint8_t)~_BV(TWSTO);
    restart=true; TWI_poll(20); CHECK(TWI_busy() && (TWCR & _BV(TWSTA)));
    event(TW_START,0); CHECK(TWDR==0xD1);
    event(TW_MR_SLA_ACK,0); event(TW_MR_DATA_NACK,0x56);
    finish(TWI_SUCCESS,0x68,1,21);

    printf("AVR TWI master simulation: %u checks passed\n", checks);
    return 0;
}
