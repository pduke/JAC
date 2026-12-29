/* JAC - 24LC256 circular event logger. SPDX-License-Identifier: MIT */
#include "external-log.h"
#include <string.h>

/* Page zero holds a format marker. A clearing marker is verified before
 * touching records, and the ready marker is committed after all pages verify. */
static const uint8_t ready_magic[4]={'J','L','G','1'};
static const uint8_t clear_magic[4]={'J','L','G','0'};
static uint16_t address(uint16_t slot) { return EXT_PAGE+slot*8u; }
uint16_t ext_next(uint16_t slot) { return ++slot==EXT_CAPACITY?0:slot; }
static bool newer(uint16_t a,uint16_t b)
{
    uint16_t d=(uint16_t)(a-b);
    return d!=0 && d<0x8000u;
}
static bool decode(const uint8_t *r,uint32_t *stamp,uint16_t *seq)
{
    uint32_t n=0;
    for (uint8_t i=4;i;--i) n=(n<<8)|r[i-1];
    if (n>3155759999UL || r[6]!=0xFF || r[7]!=0xFF) return false;
    *stamp=n; *seq=(uint16_t)r[4]|((uint16_t)r[5]<<8);
    return true;
}
static void encode(uint8_t *r,uint32_t stamp,uint16_t seq)
{
    for (uint8_t i=0;i<4;++i) { r[i]=(uint8_t)stamp; stamp>>=8; }
    r[4]=(uint8_t)seq; r[5]=(uint8_t)(seq>>8); r[6]=r[7]=0xFF;
}
void ext_init(ExtLog *e) { memset(e,0,sizeof *e); e->state=EXT_HEADER; }
void ext_clear(ExtLog *e)
{
    /* In the normal ring, all touched pages form a prefix. Recovery uses
     * the original full-chip clear marker, so an interrupted clear is safe
     * even if the volatile high-water mark was lost. */
    e->erase_end=e->used_end;
    e->state=e->erase_end?EXT_MARK:EXT_READY;
    e->waiting=false;
}
void ext_append(ExtLog *e,uint32_t stamp) { e->stamp=stamp; e->state=EXT_APPEND_READ; }
void ext_fetch(ExtLog *e,uint16_t slot) { e->cursor=slot; e->state=EXT_FETCH; }
bool ext_step(ExtLog *e,uint8_t *b,uint32_t now)
{
    uint16_t a=0, n=0;
    bool write=false;
    if (e->waiting) {
        if (now-e->written_at<6UL) return false;
        e->waiting=false;
    }
    switch (e->state) {
    case EXT_HEADER: case EXT_MARK_CHECK: case EXT_FORMAT_CHECK: n=4; break;
    case EXT_MARK: case EXT_FORMAT:
        memcpy(b+2,e->state==EXT_MARK?clear_magic:ready_magic,4);
        n=4; write=true; break;
    case EXT_ERASE: case EXT_ERASE_CHECK: case EXT_SCAN:
        a=address(e->cursor); n=EXT_PAGE; write=e->state==EXT_ERASE;
        if (write) memset(b+2,0xFF,EXT_PAGE);
        break;
    case EXT_APPEND: case EXT_APPEND_CHECK: case EXT_APPEND_READ:
        a=address(e->next); n=8; write=e->state==EXT_APPEND;
        if (write) encode(b+2,e->stamp,e->sequence);
        break;
    case EXT_FETCH: a=address(e->cursor); n=8; break;
    default: return false;
    }
    b[0]=(uint8_t)(a>>8); b[1]=(uint8_t)a;
    TWI_result r=write?TWI_master_start_write(EXT_ADDRESS,n+2,now):
        TWI_master_start_write_then_read(EXT_ADDRESS,2,n,now);
    if (r!=TWI_SUCCESS) { e->state=EXT_ERROR; return false; }
    return true;
}
void ext_complete(ExtLog *e,uint8_t *b,TWI_result result,uint16_t n,uint32_t now)
{
    uint32_t stamp; uint16_t seq;
    uint8_t expected[8];
    if (result!=TWI_SUCCESS) { e->state=EXT_ERROR; return; }
    switch (e->state) {
    case EXT_HEADER:
        if (n!=4) break;
        e->count=e->next=e->oldest=e->sequence=e->cursor=e->used_end=0;
        e->erase_end=EXT_CAPACITY; /* unformatted or interrupted clear */
        e->state=!memcmp(b,ready_magic,4)?EXT_SCAN:EXT_MARK; return;
    case EXT_MARK: case EXT_ERASE: case EXT_FORMAT: case EXT_APPEND:
        if (n!=0) break;
        ++e->state; e->waiting=true; e->written_at=now; return;
    case EXT_MARK_CHECK:
        if (n!=4 || memcmp(b,clear_magic,4)) break;
        e->cursor=0; e->state=EXT_ERASE; return;
    case EXT_ERASE_CHECK:
        if (n!=EXT_PAGE) break;
        for (uint8_t i=0;i<EXT_PAGE;++i) if (b[i]!=0xFF) { e->state=EXT_ERROR; return; }
        e->cursor+=8;
        e->state=e->cursor==e->erase_end?EXT_FORMAT:EXT_ERASE; return;
    case EXT_FORMAT_CHECK:
        if (n!=4 || memcmp(b,ready_magic,4)) break;
        e->count=e->next=e->oldest=e->sequence=e->used_end=0; e->state=EXT_READY; return;
    case EXT_SCAN:
        if (n!=EXT_PAGE) break;
        /* Include invalid/torn records, not just decodable timestamps. */
        for (uint8_t i=0;i<EXT_PAGE;++i) {
            if (b[i]!=0xFF) { e->used_end=e->cursor+8u; break; }
        }
        for (uint8_t i=0;i<8;++i) {
            if (!decode(b+8u*i,&stamp,&seq)) continue;
            uint16_t slot=e->cursor+i;
            if (!e->count || newer(seq,(uint16_t)(e->sequence-1u))) {
                e->next=ext_next(slot); e->sequence=(uint16_t)(seq+1u);
            }
            if (!e->count || newer(e->oldest_seq,seq)) {
                e->oldest=slot; e->oldest_seq=seq;
            }
            ++e->count;
        }
        e->cursor+=8;
        if (e->cursor==EXT_CAPACITY) e->state=EXT_READY;
        return;
    case EXT_APPEND_READ:
        if (n!=8) break;
        e->occupied=decode(b,&stamp,&seq);
        e->state=EXT_APPEND; return;
    case EXT_APPEND_CHECK:
        encode(expected,e->stamp,e->sequence);
        if (n!=8 || memcmp(b,expected,8)) break;
        if (!e->count) e->oldest=e->next;
        else if (e->occupied && e->oldest==e->next) e->oldest=ext_next(e->oldest);
        if (!e->occupied) ++e->count;
        uint16_t end=(uint16_t)((e->next/8u+1u)*8u);
        if (end>e->used_end) e->used_end=end;
        e->next=ext_next(e->next); ++e->sequence;
        e->state=EXT_READY; return;
    case EXT_FETCH:
        if (n!=8) break;
        e->valid=decode(b,&e->stamp,&seq); e->state=EXT_FETCHED; return;
    default: break;
    }
    e->state=EXT_ERROR;
}
