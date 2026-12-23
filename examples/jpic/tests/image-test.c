/* JAC - Paul Duke - MIT. Mock target: validate destructive command limits. */
#include "icsp.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
enum { KEY, CMD, ADDR, WRITE, READ, BULK };
enum { PAGE=0x1ff00, LAST=0x1fffe };
static bool dir[32],val[32];
static unsigned phase,bits,writes,erases,blank_reads;
static uint32_t tx,pc,pending_wait;
static uint16_t page[PIC_PAGES*PAGE_WORDS], image[PIC_PAGES*PAGE_WORDS];
static bool pages[PIC_PAGES];
static uint8_t config[10];
static bool wrong_id,bad_config,write_fail,erase_fail, advance, config_after_erase;
static unsigned sequential_reads, direct_flash_reads, progress;
void io_program_progress(void) { ++progress; }
static uint16_t answer(void) {
    if (pc==0x3ffffe) return wrong_id?0x74a0:0x7480;
    if (pc==0x3ffffc) return 0xa043;
    if (pc>=0x300000 && pc<0x30000a) return bad_config?0xfe:config[pc-0x300000];
    if (pc>=0x3c0000 && pc<=0x3c0008) {
        static const uint16_t dci[]={128,0,512,1024,28};
        return dci[(pc-0x3c0000)/2];
    }
    assert(pc<0x20000 && !(pc&1));
    return page[pc/2];
}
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
                else if (tx==0xfc || tx==0xfe) { advance=tx==0xfe; phase=READ; }
                else if (tx==0x18) { assert(pc==0); phase=BULK; }
                else if (tx==0xc0) { assert(pc<0x20000 || pc==0x300000 || pc==0x300004); phase=WRITE; }
                else if (tx==0xf0) {
                    assert(!"image writer must never erase");
                } else assert(!"unsupported command");
                break;
            case ADDR: assert(!(tx&1)); pc=tx>>1; phase=CMD; break;
            case WRITE:
                assert(!(tx&1));
                ++writes;
                if (pc<0x20000) {
                    /* A simulated failed bulk erase may leave a nonblank word.
                     * No other image writer may program a nonblank word. */
                    assert(page[pc/2]==0xffff || erase_fail);
                    if (!write_fail && page[pc/2]==0xffff) page[pc/2]=(uint16_t)(tx>>1);
                    pending_wait=75;
                } else {
                    assert(config[pc-0x300000]==0xff);
                    assert((tx>>1)==(pc==0x300000?0x8c:0x9f));
                    if (!write_fail) config[pc-0x300000]=(uint8_t)(tx>>1);
                    pending_wait=11000;
                } phase=CMD; break;
            case BULK:
                assert(tx==0x04);
                assert(writes==0);
                ++erases;
                if (!erase_fail) memset(page,0xff,sizeof page);
                if (config_after_erase) config[3]=0xdf;
                pending_wait=11000; phase=CMD; break;
            case READ:
                if (!writes && pc>=PAGE && pc<=LAST) ++blank_reads;
                if (advance) { assert(pc<0x20000); pc+=2; ++sequential_reads; }
                else if (pc<0x20000) ++direct_flash_reads;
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
    memset(image,0xff,sizeof image);
    memset(config,0xff,sizeof config);
    memset(pages,0,sizeof pages);
    pages[0]=pages[38]=pages[511]=true;
    image[0]=0xeffe; image[1]=0xf0ff; image[38*128]=0x1234; image[PIC_PAGES*PAGE_WORDS-1]=0xf013;
    wrong_id=bad_config=write_fail=erase_fail=advance=config_after_erase=false;
    sequential_reads=direct_flash_reads=progress=0;
}
static void run(icsp_image_status status,unsigned w) {
    icsp_image_result r=icsp_write_image(image,pages);
    assert(r.status==status && writes==w && erases==0);
    assert(!dir[ICSP_CLK] && !dir[ICSP_DAT] && !dir[ICSP_MCLR]);
}
static void configured(void) {
    config[0]=0x8c; config[4]=0x9f;
}
static void replace_mode(icsp_image_status status,unsigned w,unsigned e,bool full) {
    icsp_image_result r=icsp_replace_image(image,pages,full);
    assert(r.status==status && writes==w && erases==e);
    assert(!dir[ICSP_CLK] && !dir[ICSP_DAT] && !dir[ICSP_MCLR]);
}
static void replace(icsp_image_status status,unsigned w,unsigned e) {
    replace_mode(status,w,e,true);
}
int main(void) {
    reset(); run(IMAGE_OK,6); assert(progress==3);
    assert(page[0]==0xeffe && page[38*128]==0x1234 && config[0]==0x8c && config[4]==0x9f);
    phase=KEY; writes=progress=0; run(IMAGE_OK,0); assert(progress==0);
    reset(); wrong_id=true; run(IMAGE_TARGET,0);
    reset(); bad_config=true; run(IMAGE_TARGET,0);
    reset(); page[38*128+1]=0x1234; run(IMAGE_CONFLICT,0); assert(progress==0);
    reset(); config[3]=0xdf; run(IMAGE_TARGET,0);
    reset(); write_fail=true; run(IMAGE_VERIFY,1); assert(progress==1);
    reset(); pages[0]=false; run(IMAGE_EMPTY,0);
    puts("jpic: image preflight, sparse flash, config byte writes, replay, conflict and verification passed");
    reset(); configured(); page[0]=0x1111; page[999]=0x2345;
    replace(IMAGE_OK,4,1); assert(progress==3);
    assert(page[0]==0xeffe && page[999]==0xffff && page[38*128]==0x1234);
    assert(sequential_reads==2u*PIC_PAGES*PAGE_WORDS && direct_flash_reads==4);
    assert(config[0]==0x8c && config[4]==0x9f);
    reset(); replace(IMAGE_TARGET,0,0);
    reset(); configured(); wrong_id=true; replace(IMAGE_TARGET,0,0);
    reset(); configured(); config[3]=0xdf; replace(IMAGE_TARGET,0,0);
    reset(); configured(); pages[0]=false; replace(IMAGE_EMPTY,0,0);
    reset(); configured(); erase_fail=true; page[999]=0x1234;
    replace(IMAGE_ERASE,0,1);
    reset(); configured(); config_after_erase=true; replace(IMAGE_CONFIG,0,1);
    reset(); configured(); write_fail=true; replace(IMAGE_VERIFY,1,1);
    puts("jpic: PFM-only bulk erase framing, entire flash read/verify, stale page removal and failure guards passed");
    reset(); configured(); page[999]=0x1234; replace_mode(IMAGE_OK,4,1,false);
    assert(sequential_reads==3u*PAGE_WORDS && direct_flash_reads==0 && page[999]==0xffff && progress==3);
    reset(); configured(); erase_fail=true; page[38*128+5]=0x1234;
    replace_mode(IMAGE_VERIFY,4,1,false);
    reset(); configured(); write_fail=true; replace_mode(IMAGE_VERIFY,4,1,false);
    /* The fast path detects both a stuck programmed word and stale data
     * within an image page, but deliberately does not read omitted pages. */
    reset(); configured(); erase_fail=true; page[0]=0x1111;
    replace_mode(IMAGE_VERIFY,4,1,false);
    reset(); configured(); erase_fail=true; page[999]=0x1234;
    replace_mode(IMAGE_OK,4,1,false);
    assert(page[999]==0x1234 && sequential_reads==3u*PAGE_WORDS && direct_flash_reads==0);
    reset(); configured(); config_after_erase=true; replace_mode(IMAGE_CONFIG,0,1,false);
    puts("jpic: single-pass image-page verify, no per-word reads, fast erase/write failure and diagnostic scope passed");
}
