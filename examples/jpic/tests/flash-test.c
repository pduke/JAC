/* JAC - Paul Duke - MIT. Mock target: validate destructive command limits. */
#include "icsp.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
enum { KEY, CMD, ADDR, WRITE, READ };
enum { PAGE=0x1ff00, LAST=0x1fffe };
static bool dir[32],val[32];
static unsigned phase,bits,writes,erases,blank_reads;
static uint32_t tx,pc,pending_wait;
static uint16_t page[128];
static bool wrong_id,bad_config,write_fail,erase_fail;
static uint16_t answer(void) {
    if (pc==0x3ffffe) return wrong_id?0x74a0:0x7480;
    if (pc==0x3ffffc) return 0xa043;
    if (pc>=0x300000 && pc<0x30000a) return bad_config?0xfe:0xff;
    if (pc>=0x3c0000 && pc<=0x3c0008) {
        static const uint16_t dci[]={128,0,512,1024,28};
        return dci[(pc-0x3c0000)/2];
    }
    assert(pc>=PAGE && pc<=LAST && !(pc&1));
    return page[(pc-PAGE)/2];
}
void io_program_progress(void) { assert(0); }
void io_init(unsigned p) { dir[p]=val[p]=false; }
void io_dir(unsigned p,bool output) {
    if (p==ICSP_MCLR && !output) assert(!dir[ICSP_CLK] && !dir[ICSP_DAT]);
    if ((p==ICSP_CLK || p==ICSP_DAT) && output) assert(dir[ICSP_MCLR] && !val[ICSP_MCLR]);
    dir[p]=output;
}
void io_put(unsigned p,bool value) {
    if (p==ICSP_CLK && value) assert(pending_wait==0);
    if (p==ICSP_CLK && val[p] && !value) {
        assert(dir[ICSP_CLK] && dir[ICSP_MCLR] && !val[ICSP_MCLR]);
        assert(dir[ICSP_DAT]==(phase!=READ));
        if (phase!=READ) tx=(tx<<1)|val[ICSP_DAT];
        unsigned width=phase==KEY?32:phase==CMD?8:24;
        if (++bits==width) {
            switch (phase) {
            case KEY: assert(tx==0x4d434850); phase=CMD; break;
            case CMD:
                if (tx==0x80) phase=ADDR;
                else if (tx==0xfc) phase=READ;
                else if (tx==0xc0) { assert(pc==LAST); phase=WRITE; }
                else if (tx==0xf0) {
                    assert(pc==PAGE && writes==1 && page[127]==0xa55a);
                    ++erases;
                    if (!erase_fail) memset(page,0xff,sizeof page);
                    pending_wait=11000;
                } else assert(!"unsupported command");
                break;
            case ADDR: assert(!(tx&1)); pc=tx>>1; phase=CMD; break;
            case WRITE:
                assert(pc==LAST && tx==(0xa55au<<1) && blank_reads==256);
                ++writes;
                if (!write_fail) page[127]=0xa55a;
                pending_wait=75; phase=CMD; break;
            case READ:
                if (!writes && pc>=PAGE && pc<=LAST) ++blank_reads;
                phase=CMD; break;
            default: assert(0);
            }
            bits=0; tx=0;
        }
    }
    val[p]=value;
}
bool io_get(unsigned p) {
    assert(p==ICSP_DAT && phase==READ && !dir[p] && val[ICSP_CLK]);
    return (((uint32_t)answer()<<1)>>(23-bits))&1u;
}
void io_wait_us(uint32_t us) {
    if (us>=pending_wait) pending_wait=0;
    else pending_wait-=us;
}
static void reset(void) {
    icsp_init(); phase=KEY; bits=tx=pc=writes=erases=pending_wait=blank_reads=0;
    memset(page,0xff,sizeof page);
    wrong_id=bad_config=write_fail=erase_fail=false;
}
static void run(icsp_test_status status,unsigned w,unsigned e) {
    icsp_test_result r=icsp_flash_selftest();
    assert(r.status==status && writes==w && erases==e);
    assert(!dir[ICSP_CLK] && !dir[ICSP_DAT] && !dir[ICSP_MCLR]);
}
int main(void) {
    reset(); run(ICSP_TEST_OK,1,1); assert(page[127]==0xffff);
    reset(); wrong_id=true; run(ICSP_TEST_TARGET,0,0);
    reset(); bad_config=true; run(ICSP_TEST_TARGET,0,0);
    reset(); page[7]=0x1122; run(ICSP_TEST_NOT_BLANK,0,0); assert(page[7]==0x1122);
    reset(); write_fail=true; run(ICSP_TEST_WRITE_VERIFY,1,0);
    reset(); erase_fail=true; run(ICSP_TEST_ERASE_VERIFY,1,1);
    puts("jpic: final-page write/erase, timings, blank gate, target/config gate and verify failure paths passed");
}
