/* 24LC256 behavioral model. No AVR or physical EEPROM needed. */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../examples/jlog-avr/external-log.h"
static uint8_t chip[32768], buffer[EXT_BUFFER];
static uint32_t now;
static unsigned writes, page_writes;
static uint16_t a,n;
static bool writing, pending, protect, fail;
static TWI_result start(uint8_t addr,uint16_t w,uint16_t r)
{
    assert(addr==EXT_ADDRESS && !pending && w>=2 && w<=66);
    a=(uint16_t)((uint16_t)buffer[0]<<8)|buffer[1];
    writing=!r; n=writing?w-2:r;
    assert(n && (uint32_t)a+n<=sizeof chip);
    if (writing) assert(a/64==(a+n-1)/64);
    pending=true; return TWI_SUCCESS;
}
TWI_result TWI_master_start_write(uint8_t addr,uint16_t w,uint32_t t)
{ assert(t==now); return start(addr,w,0); }
TWI_result TWI_master_start_write_then_read(uint8_t addr,uint16_t w,uint16_t r,uint32_t t)
{ assert(t==now && w==2); return start(addr,w,r); }
static void tick(ExtLog *e)
{
    if (ext_step(e,buffer,now)) {
        assert(pending);
        if (fail) ext_complete(e,buffer,TWI_ADDRESS_NACK,0,now);
        else {
            if (writing) { ++writes; if (n==64) ++page_writes; if (!protect) memcpy(chip+a,buffer+2,n); }
            else memcpy(buffer,chip+a,n);
            ext_complete(e,buffer,TWI_SUCCESS,writing?0:n,now);
        }
        pending=false;
    }
    ++now;
}
static void run(ExtLog *e,uint8_t target)
{
    for (unsigned i=0;i<10000 && e->state!=target && e->state!=EXT_ERROR;++i) tick(e);
    assert(e->state==target);
}
int main(void)
{
    ExtLog e;
    /* Unknown contents are deliberately reset. Power loss mid-clear resumes. */
    memset(chip,0xA5,sizeof chip); ext_init(&e);
    for (unsigned i=0;i<300;++i) tick(&e);
    assert(e.state==EXT_ERASE || e.state==EXT_ERASE_CHECK);
    ext_init(&e); run(&e,EXT_READY); assert(!e.count && !e.next);
    for (unsigned i=64;i<sizeof chip;++i) assert(chip[i]==255);
    /* 12 events = exactly two data pages, including after reboot.
     * Existing Update 18 JLG1 format needs no migration. */
    for (unsigned i=0;i<12;++i) {
        ext_append(&e,i); run(&e,EXT_READY);
    }
    ext_init(&e); run(&e,EXT_READY);
    assert(e.count==12 && e.used_end==16);
    unsigned w=writes,pw=page_writes;
    ext_clear(&e); run(&e,EXT_READY);
    assert(writes-w==4 && page_writes-pw==2 && e.count==0 && e.used_end==0);
    for (unsigned i=64;i<sizeof chip;++i) assert(chip[i]==255);
    w=writes; ext_clear(&e); run(&e,EXT_READY); assert(writes==w);
    /* Include damaged/nondecodable nonblank pages in the clear boundary. */
    chip[64+64*4+7]=0;
    ext_init(&e); run(&e,EXT_READY);
    assert(!e.count && e.used_end==40);
    pw=page_writes; ext_clear(&e); run(&e,EXT_READY);
    assert(page_writes-pw==5 && chip[64+64*4+7]==255);
    /* A power loss during optimized clear still resumes with full erase. */
    for (unsigned i=0;i<12;++i) { ext_append(&e,i); run(&e,EXT_READY); }
    ext_clear(&e);
    while (e.state!=EXT_ERASE_CHECK) tick(&e);
    ext_init(&e); run(&e,EXT_READY); assert(!e.count);
    /* Exercise every record address, wrap both slot and 16-bit sequence. */
    e.sequence=65530u;
    for (unsigned i=0;i<EXT_CAPACITY+3u;++i) {
        ext_append(&e,100000u+i); run(&e,EXT_READY);
    }
    assert(e.count==EXT_CAPACITY && e.next==3 && e.oldest==3 && e.used_end==EXT_CAPACITY);
    assert(chip[64+6]==255 && chip[64+7]==255);
    ext_init(&e); run(&e,EXT_READY);
    assert(e.count==EXT_CAPACITY && e.next==3 && e.oldest==3 && e.used_end==EXT_CAPACITY);
    assert(e.sequence==(uint16_t)(65530u+EXT_CAPACITY+3u));
    for (uint16_t i=0,slot=e.oldest;i<EXT_CAPACITY;++i,slot=ext_next(slot)) {
        ext_fetch(&e,slot); run(&e,EXT_FETCHED);
        assert(e.valid && e.stamp==100003u+i); e.state=EXT_READY;
    }
    /* Clear is recoverable; timestamps and sequence restart. */
    ext_clear(&e); for (unsigned i=0;i<100;++i) tick(&e);
    ext_init(&e); run(&e,EXT_READY); assert(!e.count && !e.sequence);
    ext_append(&e,0); run(&e,EXT_READY);
    ext_append(&e,0); run(&e,EXT_READY);
    ext_init(&e); run(&e,EXT_READY); assert(e.count==2 && e.next==2 && e.oldest==0);
    protect=true; ext_append(&e,100); run(&e,EXT_ERROR); assert(e.count==2);
    protect=false; ext_init(&e); run(&e,EXT_READY); assert(e.count==2);
    fail=true; ext_init(&e); run(&e,EXT_ERROR); fail=false;
    /* Timing across uint32 millisecond wrap. */
    ext_init(&e); run(&e,EXT_READY); now=UINT32_MAX-4u;
    ext_append(&e,100); run(&e,EXT_READY); assert(e.count==3);
    printf("24LC256 format, 12-record two-page clear, empty clear, damaged page, interrupted erase, 4088-slot ring, sequence wrap, reboot, readback, WP, NACK, tick wrap passed\n");
}
